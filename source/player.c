/* player.c —— libavformat/libavcodec/libswscale 解码
 *
 * 两个关键点：
 * 1) 音频绝不阻塞主线程。audout 用 8 个缓冲轮转，只 append 不 wait，
 *    拿不到空缓冲就丢掉这一段——宁可掉几声，也不能把 UI 卡死。
 * 2) 视频整块读进内存，用自定义 AVIO 喂解封装器，不依赖 FFmpeg 的协议层。
 */
#include "player.h"
#include "gfx.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

Player g_pl;
char g_pl_err[160] = "";

static int s_frames = 0;
static bool s_have_frame = false;

static AVFormatContext *s_fmt = NULL;
static AVCodecContext  *s_vctx = NULL, *s_actx = NULL;
static struct SwsContext *s_sws = NULL;
static SwrContext      *s_swr = NULL;
static AVFrame *s_vframe = NULL, *s_aframe = NULL;
static AVPacket *s_pkt = NULL;
static uint8_t *s_rgba = NULL;
static int s_rgba_ls = 0;
static int s_vi = -1, s_ai = -1;
static double s_start = 0.0;

/* ---------------- 音频输出：非阻塞 ---------------- */

#define AUD_N      8
#define AUD_BUFSZ  0x2000

static AudioOutBuffer s_ab[AUD_N];
static u8  *s_abuf[AUD_N];
static int  s_afree[AUD_N];
static bool s_audio_ready = false;
static bool s_audio_dead = false;
static int  s_audio_drops = 0;

static void audio_init(void)
{
    if (s_audio_ready) return;
    if (R_FAILED(audoutInitialize())) { s_audio_dead = true; return; }
    if (R_FAILED(audoutStartAudioOut())) { audoutExit(); s_audio_dead = true; return; }

    for (int i = 0; i < AUD_N; i++) {
        s_abuf[i] = (u8 *)memalign(0x1000, AUD_BUFSZ);
        if (!s_abuf[i]) { s_audio_dead = true; return; }
        memset(&s_ab[i], 0, sizeof(AudioOutBuffer));
        s_ab[i].next = NULL;
        s_ab[i].buffer = s_abuf[i];
        s_ab[i].buffer_size = AUD_BUFSZ;
        s_ab[i].data_size = 0;
        s_afree[i] = 1;
    }
    s_audio_ready = true;
}

static void audio_reap(void)
{
    if (!s_audio_ready) return;
    AudioOutBuffer *rel[AUD_N];
    u32 cnt = 0;
    if (R_FAILED(audoutGetReleasedAudioOutBuffer(rel, &cnt))) return;
    for (u32 i = 0; i < cnt && i < AUD_N; i++)
        for (int j = 0; j < AUD_N; j++)
            if (rel[i] == &s_ab[j]) s_afree[j] = 1;
}

static void audio_play(uint8_t *pcm, int bytes, float vol)
{
    if (!s_audio_ready || bytes <= 0) return;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;

    audio_reap();

    int slot = -1;
    for (int i = 0; i < AUD_N; i++) if (s_afree[i]) { slot = i; break; }
    if (slot < 0) { s_audio_drops++; return; }      /* 没有空位：丢掉，不等待 */

    int n = bytes;
    if (n > AUD_BUFSZ) n = AUD_BUFSZ;
    memcpy(s_abuf[slot], pcm, (size_t)n);
    if (n < AUD_BUFSZ) memset(s_abuf[slot] + n, 0, (size_t)(AUD_BUFSZ - n));

    if (vol < 0.995f) {
        int16_t *s = (int16_t *)s_abuf[slot];
        int cnt = n / 2;
        for (int i = 0; i < cnt; i++) s[i] = (int16_t)(s[i] * vol);
    }
    armDCacheFlush(s_abuf[slot], AUD_BUFSZ);

    s_ab[slot].data_size = (u64)n;
    s_ab[slot].data_offset = 0;
    s_ab[slot].next = NULL;
    if (R_FAILED(audoutAppendAudioOutBuffer(&s_ab[slot]))) return;
    s_afree[slot] = 0;
}

static void audio_exit(void)
{
    if (!s_audio_ready) return;
    audoutStopAudioOut();
    audoutExit();
    for (int i = 0; i < AUD_N; i++) {
        if (s_abuf[i]) { free(s_abuf[i]); s_abuf[i] = NULL; }
        s_afree[i] = 1;
    }
    s_audio_ready = false;
}

const char *player_audio_status(void)
{
    if (s_audio_dead) return "failed";
    if (!s_audio_ready) return "off";
    if (s_audio_drops > 200) return "drop-heavy";
    return "ok";
}

/* ---------------- 增长中的文件 AVIO ----------------
 *
 * 不把整段视频读进内存，而是边下边读：
 *   - 下载线程往文件尾追加，这里只读「已经落盘」的那一段
 *   - 读到已下载末尾就返回 EOF，player_step 发现还没下完就清掉 eof 标记，
 *     下一帧再试，主线程从头到尾不阻塞
 */
#define AVIO_SZ (64 * 1024)

static FILE *s_fp = NULL;
static long  s_end = 0;            /* 最近一次探测到的文件长度 */
static AVIOContext *s_avio = NULL;
static bool  s_dl_done = true;     /* 下载完成？本地文件恒为 true */
static bool  s_buffering = false;

void player_set_live(void) { s_dl_done = false; s_buffering = false; }
void player_set_done(void) { s_dl_done = true; }
bool player_buffering(void) { return s_buffering; }

static long fp_len(void)
{
    if (!s_fp) return 0;
    long save = ftell(s_fp);
    if (fseek(s_fp, 0, SEEK_END) != 0) return s_end;
    long n = ftell(s_fp);
    fseek(s_fp, save, SEEK_SET);
    return n > 0 ? n : 0;
}

static int f_read(void *opaque, uint8_t *buf, int size)
{
    (void)opaque;
    if (size <= 0 || !s_fp) return AVERROR_EOF;
    long cur = ftell(s_fp);
    if (cur < 0) return AVERROR_EOF;
    if (cur >= s_end) {
        long n = fp_len();
        if (n > s_end) s_end = n;
    }
    if (cur >= s_end) return AVERROR_EOF;      /* 还没下到这儿，先空转 */
    int want = size;
    if (cur + want > s_end) want = (int)(s_end - cur);
    int got = (int)fread(buf, 1, (size_t)want, s_fp);
    if (got <= 0) return AVERROR_EOF;
    return got;
}

static int64_t f_seek(void *opaque, int64_t off, int whence)
{
    (void)opaque;
    whence &= ~AVSEEK_FORCE;
    if (whence == AVSEEK_SIZE) {
        long n = fp_len();
        if (n > s_end) s_end = n;
        return s_end;
    }
    if (!s_fp) return -1;
    long base;
    if (whence == SEEK_SET) base = 0;
    else if (whence == SEEK_CUR) { base = ftell(s_fp); if (base < 0) base = 0; }
    else if (whence == SEEK_END) base = fp_len();
    else return -1;
    long pos = base + (long)off;
    if (pos < 0) pos = 0;
    if (fseek(s_fp, pos, SEEK_SET) != 0) return -1;
    return pos;
}

static void avio_destroy(void)
{
    if (s_avio) {
        uint8_t *b = s_avio->buffer;
        s_avio->buffer = NULL;          /* 缓冲归我们自己管，防止被重复释放 */
        avio_context_free(&s_avio);
        if (b) av_free(b);
        s_avio = NULL;
    }
}

static bool avio_create(void)
{
    avio_destroy();
    uint8_t *buf = (uint8_t *)av_malloc(AVIO_SZ);
    if (!buf) return false;
    AVIOContext *a = avio_alloc_context(buf, AVIO_SZ, 0, NULL, f_read, NULL, f_seek);
    if (!a) { av_free(buf); return false; }
    a->seekable = AVIO_SEEKABLE_NORMAL;
    s_avio = a;
    return true;
}

/* 只打开文件句柄，不读内容 */
static bool file_open(const char *path, char *why, size_t whysz)
{
    s_fp = fopen(path, "rb");
    if (!s_fp) { snprintf(why, whysz, "fopen 失败"); return false; }
    s_end = fp_len();
    if (s_end <= 0) {
        fclose(s_fp); s_fp = NULL;
        snprintf(why, whysz, "文件为空");
        return false;
    }
    return true;
}

/* ---------------- 打开 / 关闭 ---------------- */

static void release_all(void)
{
    if (s_pkt) av_packet_free(&s_pkt);
    if (s_vframe) av_frame_free(&s_vframe);
    if (s_aframe) av_frame_free(&s_aframe);
    if (s_rgba) { av_freep(&s_rgba); s_rgba = NULL; }
    if (s_sws) { sws_freeContext(s_sws); s_sws = NULL; }
    if (s_swr) { swr_free(&s_swr); s_swr = NULL; }
    if (s_vctx) avcodec_free_context(&s_vctx);
    if (s_actx) avcodec_free_context(&s_actx);
    if (s_fmt) avformat_close_input(&s_fmt);
    s_fmt = NULL; s_vctx = NULL; s_actx = NULL;
    s_vi = s_ai = -1;
    avio_destroy();
    if (s_fp) { fclose(s_fp); s_fp = NULL; }
    s_end = 0;
    s_buffering = false;
    s_have_frame = false;
    s_rgba_ls = 0;
    audio_exit();
}

static void set_err(const char *what, int err)
{
    char buf[96] = "";
    if (err) av_strerror(err, buf, sizeof(buf));
    snprintf(g_pl_err, sizeof(g_pl_err), "%s%s%s", what, err ? ": " : "", buf);
}

bool player_open(const char *path, int dx, int dy, int dw, int dh)
{
    release_all();
    memset(&g_pl, 0, sizeof(g_pl));
    memset(g_pl_err, 0, sizeof(g_pl_err));
    s_frames = 0;
    s_audio_drops = 0;
    g_pl.volume = 1.0f;
    g_pl.dx = dx; g_pl.dy = dy; g_pl.dw = dw; g_pl.dh = dh;
    snprintf(g_pl.path, sizeof(g_pl.path), "%s", path ? path : "(null)");

    char why[96] = "";
    if (!file_open(path, why, sizeof(why))) {
        snprintf(g_pl_err, sizeof(g_pl_err), "读文件失败: %s", why);
        release_all();
        return false;
    }
    if (!avio_create()) {
        snprintf(g_pl_err, sizeof(g_pl_err), "AVIO 分配失败");
        release_all();
        return false;
    }

    s_fmt = avformat_alloc_context();
    if (!s_fmt) {
        snprintf(g_pl_err, sizeof(g_pl_err), "avformat_alloc_context 失败");
        release_all();
        return false;
    }
    s_fmt->pb = s_avio;
    s_fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

    AVDictionary *opts = NULL;
    av_dict_set(&opts, "probesize", "4000000", 0);
    av_dict_set(&opts, "analyzeduration", "2000000", 0);

    int ret = avformat_open_input(&s_fmt, NULL, NULL, &opts);
    av_dict_free(&opts);
    if (ret < 0) {
        s_fmt = NULL;
        set_err("avformat_open_input", ret);
        release_all();
        return false;
    }
    ret = avformat_find_stream_info(s_fmt, NULL);
    if (ret < 0) {
        set_err("find_stream_info", ret);
        release_all();
        return false;
    }

    s_vi = av_find_best_stream(s_fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    s_ai = av_find_best_stream(s_fmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    if (s_vi < 0) {
        snprintf(g_pl_err, sizeof(g_pl_err), "没有视频轨道");
        release_all();
        return false;
    }

    const AVCodec *dec = avcodec_find_decoder(s_fmt->streams[s_vi]->codecpar->codec_id);
    if (!dec) {
        snprintf(g_pl_err, sizeof(g_pl_err), "找不到解码器 codec=%d",
                 (int)s_fmt->streams[s_vi]->codecpar->codec_id);
        release_all();
        return false;
    }
    s_vctx = avcodec_alloc_context3(dec);
    if (!s_vctx) {
        snprintf(g_pl_err, sizeof(g_pl_err), "解码上下文分配失败");
        release_all();
        return false;
    }
    if (avcodec_parameters_to_context(s_vctx, s_fmt->streams[s_vi]->codecpar) < 0 ||
        avcodec_open2(s_vctx, dec, NULL) < 0) {
        snprintf(g_pl_err, sizeof(g_pl_err), "解码器打不开 (%s)", dec->name);
        release_all();
        return false;
    }

    g_pl.vw = s_vctx->width;
    g_pl.vh = s_vctx->height;
    s_sws = sws_getContext(s_vctx->width, s_vctx->height, s_vctx->pix_fmt,
                           dw, dh, AV_PIX_FMT_RGBA,
                           SWS_FAST_BILINEAR, NULL, NULL, NULL);
    if (!s_sws) {
        snprintf(g_pl_err, sizeof(g_pl_err), "缩放器创建失败 %dx%d", s_vctx->width, s_vctx->height);
        release_all();
        return false;
    }
    s_rgba_ls = dw * 4;
    s_rgba = (uint8_t *)av_malloc((size_t)s_rgba_ls * (size_t)dh);
    s_vframe = av_frame_alloc();
    if (!s_rgba || !s_vframe) {
        snprintf(g_pl_err, sizeof(g_pl_err), "帧缓冲分配失败");
        release_all();
        return false;
    }

    if (s_ai >= 0) {
        const AVCodec *adec = avcodec_find_decoder(s_fmt->streams[s_ai]->codecpar->codec_id);
        if (adec) {
            s_actx = avcodec_alloc_context3(adec);
            if (s_actx && avcodec_parameters_to_context(s_actx, s_fmt->streams[s_ai]->codecpar) >= 0
                && avcodec_open2(s_actx, adec, NULL) >= 0) {
                AVChannelLayout out_layout = AV_CHANNEL_LAYOUT_STEREO;
                if (swr_alloc_set_opts2(&s_swr, &out_layout, AV_SAMPLE_FMT_S16, 48000,
                                        &s_actx->ch_layout, s_actx->sample_fmt,
                                        s_actx->sample_rate, 0, NULL) >= 0) {
                    if (swr_init(s_swr) < 0) { swr_free(&s_swr); s_swr = NULL; }
                }
                s_aframe = av_frame_alloc();
                audio_init();
                g_pl.has_audio = s_audio_ready;
            } else if (s_actx) {
                avcodec_free_context(&s_actx);
            }
        }
    }

    s_pkt = av_packet_alloc();
    s_start = av_gettime_relative() / 1000000.0;
    g_pl.pos = 0.0;
    g_pl.dur = s_fmt->duration > 0 ? (double)s_fmt->duration / AV_TIME_BASE : 0.0;
    if (g_pl.dur <= 0)
        g_pl.dur = s_fmt->streams[s_vi]->duration * av_q2d(s_fmt->streams[s_vi]->time_base);
    g_pl.open = true;
    g_pl.playing = true;
    return true;
}

bool player_relayout(int dx, int dy, int dw, int dh)
{
    if (!g_pl.open || !s_vctx || dw <= 0 || dh <= 0) return false;
    if (dw == g_pl.dw && dh == g_pl.dh) { g_pl.dx = dx; g_pl.dy = dy; return true; }
    if (s_sws) { sws_freeContext(s_sws); s_sws = NULL; }
    if (s_rgba) { av_free(s_rgba); s_rgba = NULL; }
    s_sws = sws_getContext(s_vctx->width, s_vctx->height, s_vctx->pix_fmt,
                           dw, dh, AV_PIX_FMT_RGBA, SWS_FAST_BILINEAR, NULL, NULL, NULL);
    if (!s_sws) { snprintf(g_pl_err, sizeof(g_pl_err), "重新缩放失败"); return false; }
    s_rgba_ls = dw * 4;
    s_rgba = (uint8_t *)av_malloc((size_t)s_rgba_ls * (size_t)dh);
    if (!s_rgba) { snprintf(g_pl_err, sizeof(g_pl_err), "重新分配帧缓冲失败"); return false; }
    s_have_frame = false;
    g_pl.dx = dx; g_pl.dy = dy; g_pl.dw = dw; g_pl.dh = dh;
    return true;
}

void player_close(void)
{
    if (!g_pl.open) return;
    release_all();
    memset(&g_pl, 0, sizeof(g_pl));
}

void player_toggle(void) { g_pl.playing = !g_pl.playing; }

int player_frames(void) { return s_frames; }
bool player_has_frame(void) { return s_have_frame; }

static void seek_to(double t)
{
    if (s_vi < 0) return;
    if (t < 0) t = 0;
    if (g_pl.dur > 0 && t > g_pl.dur - 0.15) t = g_pl.dur * 0.02;
    int64_t ts = (int64_t)(t / av_q2d(s_fmt->streams[s_vi]->time_base));
    if (av_seek_frame(s_fmt, s_vi, ts, AVSEEK_FLAG_BACKWARD) >= 0) {
        if (s_vctx) avcodec_flush_buffers(s_vctx);
        if (s_actx) avcodec_flush_buffers(s_actx);
        g_pl.eof = false;
        g_pl.pos = t;
        s_start = av_gettime_relative() / 1000000.0 - t;
    }
}

void player_seek_abs(double sec) { if (g_pl.open) seek_to(sec); }

void player_seek_rel(double sec)
{
    if (!g_pl.open) return;
    double t = g_pl.pos + sec;
    if (t < -1.0) t = 0;
    seek_to(t);
}

void player_blit(void)
{
    if (!s_have_frame || !s_rgba) return;
    int x0 = g_pl.dx, y0 = g_pl.dy, w = g_pl.dw, h = g_pl.dh;
    for (int y = 0; y < h; y++) {
        int cy = y0 + y;
        if (cy < 0 || cy >= g_cv.h) continue;
        u32 *drow = g_cv.px + (size_t)cy * g_cv.stride;
        const u32 *srow = (const u32 *)(s_rgba + (size_t)y * s_rgba_ls);
        int xa = x0 < 0 ? 0 : x0;
        int xb = x0 + w; if (xb > g_cv.w) xb = g_cv.w;
        for (int x = xa; x < xb; x++) drow[x] = srow[x - x0] | 0xFF000000;
    }
}

/* ---------------- 每帧推进 ---------------- */

static void pump_audio(void)
{
    while (s_aframe && avcodec_receive_frame(s_actx, s_aframe) == 0) {
        int out_samples = swr_get_out_samples(s_swr, s_aframe->nb_samples);
        uint8_t *outbuf = NULL;
        int out_ls = 0;
        if (out_samples <= 0) break;
        if (av_samples_alloc(&outbuf, &out_ls, 2, out_samples, AV_SAMPLE_FMT_S16, 0) < 0) break;
        int got = swr_convert(s_swr, &outbuf, out_samples,
                              (const uint8_t **)s_aframe->data, s_aframe->nb_samples);
        if (got > 0) audio_play(outbuf, got * 4, g_pl.volume);
        av_freep(&outbuf);
    }
}

void player_step(void)
{
    if (!g_pl.open || !g_pl.playing || !s_pkt || !s_fmt) return;

    u64 t0 = av_gettime_relative();
    for (int guard = 0; guard < 8; guard++) {
        if (av_gettime_relative() - t0 > 12000) break;   /* 一帧最多占 12ms 的 CPU */

        int ret = av_read_frame(s_fmt, s_pkt);
        if (ret < 0) {
            if (!s_dl_done) {
                /* 只是下载还没追上播放位置：清掉 EOF 标记，下一帧接着试 */
                if (s_fmt->pb) s_fmt->pb->eof_reached = 0;
                s_buffering = true;
                return;
            }
            seek_to(0.0);                                 /* 本地文件：循环播放 */
            return;
        }
        s_buffering = false;

        if (s_pkt->stream_index == s_vi && s_vctx && s_sws) {
            if (avcodec_send_packet(s_vctx, s_pkt) >= 0) {
                while (avcodec_receive_frame(s_vctx, s_vframe) == 0) {
                    uint8_t *dst_planes[4] = { s_rgba, NULL, NULL, NULL };
                    int dst_ls[4] = { s_rgba_ls, 0, 0, 0 };
                    sws_scale(s_sws, (const uint8_t *const *)s_vframe->data,
                              s_vframe->linesize, 0, s_vctx->height, dst_planes, dst_ls);
                    s_frames++;
                    s_have_frame = true;

                    double pts = 0.0;
                    if (s_vframe->best_effort_timestamp != AV_NOPTS_VALUE)
                        pts = s_vframe->best_effort_timestamp *
                              av_q2d(s_fmt->streams[s_vi]->time_base);
                    g_pl.pos = pts;
                }
            }
        } else if (s_pkt->stream_index == s_ai && s_actx && s_swr && s_aframe) {
            if (avcodec_send_packet(s_actx, s_pkt) >= 0) pump_audio();
        }
        av_packet_unref(s_pkt);

        /* 追到实时就收手，把时间让给 UI */
        double now = av_gettime_relative() / 1000000.0 - s_start;
        if (s_have_frame && g_pl.pos + 0.02 > now) break;
    }
}
