/* player.c —— libavformat/libavcodec/libswscale 解码，帧直接写进 gfx 画布 */
#include "player.h"
#include "gfx.h"

#include <stdio.h>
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
static bool s_audio_ready = false;

/* ---------------- 音频输出 ---------------- */

static void audio_init(void)
{
    if (s_audio_ready) return;
    if (R_SUCCEEDED(audoutInitialize())) {
        audoutStartAudioOut();
        s_audio_ready = true;
    }
}

static void audio_exit(void)
{
    if (!s_audio_ready) return;
    audoutStopAudioOut();
    audoutExit();
    s_audio_ready = false;
}

static void audio_play(uint8_t *pcm, int bytes, float vol)
{
    static AudioOutBuffer s_ab;
    static uint8_t *s_abuf = NULL;
    static size_t s_acap = 0;
    if (!s_audio_ready || bytes <= 0) return;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;

    /* audout 要求 0x1000 对齐的缓冲区，这里拷进自管的对齐内存 */
    size_t need = ((size_t)bytes + 0xFFFu) & ~(size_t)0xFFF;
    if (need > s_acap) {
        if (s_abuf) free(s_abuf);
        s_abuf = (uint8_t *)memalign(0x1000, need);
        s_acap = s_abuf ? need : 0;
        if (!s_abuf) return;
    }
    memcpy(s_abuf, pcm, (size_t)bytes);
    memset(s_abuf + bytes, 0, need - (size_t)bytes);
    if (vol < 0.995f) {
        int16_t *s = (int16_t *)s_abuf;
        int n = bytes / 2;
        for (int i = 0; i < n; i++) s[i] = (int16_t)(s[i] * vol);
    }
    armDCacheFlush(s_abuf, need);

    memset(&s_ab, 0, sizeof(s_ab));
    s_ab.next = NULL;
    s_ab.buffer = s_abuf;
    s_ab.buffer_size = need;
    s_ab.data_size = (u64)bytes;
    AudioOutBuffer *released = &s_ab;
    u32 released_count = 0;
    if (R_FAILED(audoutPlayBuffer(&s_ab, &released))) return;
    audoutWaitPlayFinish(&released, &released_count, UINT64_MAX);
}

/* ---------------- 打开 / 关闭 ---------------- */

/* ---------------- 内存 AVIO：不依赖任何协议实现 ---------------- */

static uint8_t *s_mem = NULL;            /* 整个媒体文件 */
static size_t   s_memlen = 0;
static size_t   s_mempos = 0;
static AVIOContext *s_avio = NULL;       /* 全生命周期复用，避免反复分配 */

static int mem_read(void *opaque, uint8_t *buf, int size)
{
    (void)opaque;
    if (size <= 0) return 0;
    size_t left = s_memlen > s_mempos ? s_memlen - s_mempos : 0;
    if (left == 0) return AVERROR_EOF;
    if ((size_t)size > left) size = (int)left;
    memcpy(buf, s_mem + s_mempos, (size_t)size);
    s_mempos += (size_t)size;
    return size;
}

static int64_t mem_seek(void *opaque, int64_t off, int whence)
{
    (void)opaque;
    int64_t base;
    whence &= ~AVSEEK_FORCE;
    if (whence == AVSEEK_SIZE) return (int64_t)s_memlen;
    if (whence == SEEK_SET) base = 0;
    else if (whence == SEEK_CUR) base = (int64_t)s_mempos;
    else if (whence == SEEK_END) base = (int64_t)s_memlen;
    else return -1;
    int64_t pos = base + off;
    if (pos < 0) pos = 0;
    if (pos > (int64_t)s_memlen) pos = (int64_t)s_memlen;
    s_mempos = (size_t)pos;
    return pos;
}

static bool mem_load(const char *path, char *why, size_t whysz)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(why, whysz, "fopen 失败 %s", path ? path : "(null)");
        return false;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) {
        fclose(f);
        snprintf(why, whysz, "文件为空");
        return false;
    }
    size_t cap = ((size_t)n + 0xFFFu) & ~(size_t)0xFFFu;
    uint8_t *buf = (uint8_t *)memalign(0x1000, cap);
    if (!buf) {
        fclose(f);
        snprintf(why, whysz, "内存不足 %ld 字节", n);
        return false;
    }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) {
        free(buf);
        snprintf(why, whysz, "读取不完整 %zu/%ld", got, n);
        return false;
    }
    armDCacheFlush(buf, cap);
    s_mem = buf;
    s_memlen = got;
    s_mempos = 0;
    return true;
}

static bool avio_ensure(void)
{
    if (s_avio) return true;
    uint8_t *buf = (uint8_t *)av_malloc(65536);
    if (!buf) return false;
    s_avio = avio_alloc_context(buf, 65536, 0, NULL, mem_read, NULL, mem_seek);
    if (!s_avio) { av_free(buf); return false; }
    return true;
}

static void release_all(void)
{
    if (s_pkt) av_packet_free(&s_pkt);
    if (s_vframe) av_frame_free(&s_vframe);
    if (s_aframe) av_frame_free(&s_aframe);
    if (s_rgba) av_freep(&s_rgba);
    if (s_sws) sws_freeContext(s_sws);
    if (s_swr) swr_free(&s_swr);
    if (s_vctx) avcodec_free_context(&s_vctx);
    if (s_actx) avcodec_free_context(&s_actx);
    if (s_fmt) avformat_close_input(&s_fmt);
    s_sws = NULL; s_swr = NULL; s_rgba = NULL;
    s_vctx = NULL; s_actx = NULL; s_fmt = NULL;
    s_vi = s_ai = -1;
    if (s_mem) { free(s_mem); s_mem = NULL; }
    s_memlen = s_mempos = 0;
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
    g_pl.volume = 1.0f;
    g_pl.dx = dx; g_pl.dy = dy; g_pl.dw = dw; g_pl.dh = dh;
    snprintf(g_pl.path, sizeof(g_pl.path), "%s", path ? path : "(null)");

    avformat_network_init();

    /* 1) 整块读进内存。romfs 与 sdmc 一视同仁，不依赖 FFmpeg 的文件协议是否被裁掉 */
    char why[96] = "";
    if (!mem_load(path, why, sizeof(why))) {
        snprintf(g_pl_err, sizeof(g_pl_err), "读文件失败: %s", why);
        release_all();
        g_pl.open = false;
        return false;
    }
    if (!avio_ensure()) {
        snprintf(g_pl_err, sizeof(g_pl_err), "AVIO 分配失败");
        release_all();
        g_pl.open = false;
        return false;
    }

    s_avio->seekable = AVIO_SEEKABLE_NORMAL;
    s_fmt = avformat_alloc_context();
    if (!s_fmt) {
        snprintf(g_pl_err, sizeof(g_pl_err), "avformat_alloc_context 失败");
        release_all();
        g_pl.open = false;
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
        g_pl.open = false;
        return false;
    }
    ret = avformat_find_stream_info(s_fmt, NULL);
    if (ret < 0) {
        set_err("find_stream_info", ret);
        release_all();
        g_pl.open = false;
        return false;
    }

    s_vi = av_find_best_stream(s_fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    s_ai = av_find_best_stream(s_fmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);

    if (s_vi >= 0) {
        const AVCodec *dec = avcodec_find_decoder(s_fmt->streams[s_vi]->codecpar->codec_id);
        if (dec) {
            s_vctx = avcodec_alloc_context3(dec);
            if (s_vctx) {
                avcodec_parameters_to_context(s_vctx, s_fmt->streams[s_vi]->codecpar);
                if (avcodec_open2(s_vctx, dec, NULL) < 0) {
                    avcodec_free_context(&s_vctx);
                } else {
                    g_pl.vw = s_vctx->width;
                    g_pl.vh = s_vctx->height;
                    s_sws = sws_getContext(s_vctx->width, s_vctx->height, s_vctx->pix_fmt,
                                           dw, dh, AV_PIX_FMT_RGBA,
                                           SWS_FAST_BILINEAR, NULL, NULL, NULL);
                    s_vframe = av_frame_alloc();
                    s_rgba_ls = dw * 4;
                    s_rgba = (uint8_t *)av_malloc((size_t)s_rgba_ls * dh);
                }
            }
        }
    }

    if (s_ai >= 0) {
        const AVCodec *dec = avcodec_find_decoder(s_fmt->streams[s_ai]->codecpar->codec_id);
        if (dec) {
            s_actx = avcodec_alloc_context3(dec);
            if (s_actx) {
                avcodec_parameters_to_context(s_actx, s_fmt->streams[s_ai]->codecpar);
                if (avcodec_open2(s_actx, dec, NULL) < 0) {
                    avcodec_free_context(&s_actx);
                } else {
                    AVChannelLayout out_layout = AV_CHANNEL_LAYOUT_STEREO;
                    if (swr_alloc_set_opts2(&s_swr, &out_layout, AV_SAMPLE_FMT_S16, 48000,
                                            &s_actx->ch_layout, s_actx->sample_fmt,
                                            s_actx->sample_rate, 0, NULL) >= 0) {
                        if (swr_init(s_swr) < 0) { swr_free(&s_swr); s_swr = NULL; }
                    }
                    s_aframe = av_frame_alloc();
                    audio_init();
                    g_pl.has_audio = s_audio_ready;
                }
            }
        }
    }

    s_pkt = av_packet_alloc();
    s_start = av_gettime_relative() / 1000000.0;
    g_pl.pos = 0.0;
    g_pl.dur = s_fmt->duration > 0 ? (double)s_fmt->duration / AV_TIME_BASE : 0.0;
    if (g_pl.dur <= 0 && s_vi >= 0)
        g_pl.dur = s_fmt->streams[s_vi]->duration * av_q2d(s_fmt->streams[s_vi]->time_base);
    g_pl.open = true;
    g_pl.playing = true;
    g_pl.eof = false;
    return true;
}

void player_close(void)
{
    if (!g_pl.open) return;
    release_all();
    memset(&g_pl, 0, sizeof(g_pl));
}

void player_toggle(void)
{
    g_pl.playing = !g_pl.playing;
}

/* 相对跳转（秒），播放页的左右快退快进用 */
void player_seek_abs(double sec)
{
    if (!g_pl.open || s_vi < 0) return;
    double t = sec;
    if (t < 0) t = 0;
    if (g_pl.dur > 0 && t > g_pl.dur - 0.1) t = g_pl.dur - 0.1;
    int64_t ts = (int64_t)(t / av_q2d(s_fmt->streams[s_vi]->time_base));
    if (av_seek_frame(s_fmt, s_vi, ts, AVSEEK_FLAG_BACKWARD) >= 0) {
        if (s_vctx) avcodec_flush_buffers(s_vctx);
        if (s_actx) avcodec_flush_buffers(s_actx);
        g_pl.eof = false;
        g_pl.pos = t;
        s_start = av_gettime_relative() / 1000000.0 - t;
    }
}

int player_frames(void) { return s_frames; }

void player_seek_rel(double sec)
{
    if (!g_pl.open || s_vi < 0) return;
    double t = g_pl.pos + sec;
    if (t < 0) t = 0;
    if (g_pl.dur > 0 && t > g_pl.dur - 0.2) t = g_pl.dur - 0.2;
    int64_t ts = (int64_t)(t / av_q2d(s_fmt->streams[s_vi]->time_base));
    if (av_seek_frame(s_fmt, s_vi, ts, AVSEEK_FLAG_BACKWARD) >= 0) {
        if (s_vctx) avcodec_flush_buffers(s_vctx);
        if (s_actx) avcodec_flush_buffers(s_actx);
        g_pl.eof = false;
        s_start = av_gettime_relative() / 1000000.0 - t;
    }
}

/* ---------------- 每帧推进 ---------------- */

void player_step(void)
{
    if (!g_pl.open || !g_pl.playing || !s_pkt) return;

    int ret = av_read_frame(s_fmt, s_pkt);
    if (ret < 0) {
        /* 循环播放 */
        player_seek_rel(-9999.0);
        return;
    }

    if (s_pkt->stream_index == s_vi && s_vctx && s_sws) {
        avcodec_send_packet(s_vctx, s_pkt);
        while (avcodec_receive_frame(s_vctx, s_vframe) == 0) {
            uint8_t *dst_planes[4] = { s_rgba, NULL, NULL, NULL };
            int dst_ls[4] = { s_rgba_ls, 0, 0, 0 };
            sws_scale(s_sws, (const uint8_t *const *)s_vframe->data, s_vframe->linesize, 0,
                      s_vctx->height, dst_planes, dst_ls);

            s_frames++;
            /* 把这一帧贴进画布 */
            int x0 = g_pl.dx, y0 = g_pl.dy;
            int w = g_pl.dw, h = g_pl.dh;
            for (int y = 0; y < h; y++) {
                int cy = y0 + y;
                if (cy < 0 || cy >= g_cv.h) continue;
                u32 *drow = g_cv.px + (size_t)cy * g_cv.stride;
                u32 *srow = (u32 *)(s_rgba + (size_t)y * s_rgba_ls);
                for (int x = 0; x < w; x++) {
                    int cx = x0 + x;
                    if (cx < 0 || cx >= g_cv.w) continue;
                    drow[cx] = srow[x] | 0xFF000000;
                }
            }

            double pts = 0.0;
            if (s_vframe->best_effort_timestamp != AV_NOPTS_VALUE)
                pts = s_vframe->best_effort_timestamp * av_q2d(s_fmt->streams[s_vi]->time_base);
            g_pl.pos = pts;
            double now = av_gettime_relative() / 1000000.0 - s_start;
            if (pts > now) {
                double wait = (pts - now) * 1000.0;
                if (wait > 40) wait = 40;       /* 最多等 40ms，别把 UI 卡死 */
                svcSleepThread((u64)(wait * 1000000.0));
            }
        }
    } else if (s_pkt->stream_index == s_ai && s_actx && s_swr) {
        avcodec_send_packet(s_actx, s_pkt);
        while (avcodec_receive_frame(s_actx, s_aframe) == 0) {
            int out_samples = swr_get_out_samples(s_swr, s_aframe->nb_samples);
            uint8_t *outbuf = NULL;
            int out_ls = 0;
            if (av_samples_alloc(&outbuf, &out_ls, 2, out_samples, AV_SAMPLE_FMT_S16, 0) < 0) break;
            int got = swr_convert(s_swr, &outbuf, out_samples,
                                  (const uint8_t **)s_aframe->data, s_aframe->nb_samples);
            if (got > 0) audio_play(outbuf, got * 2 * 2, g_pl.volume);
            av_freep(&outbuf);
        }
    }
    av_packet_unref(s_pkt);
}
