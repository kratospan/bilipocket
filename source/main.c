/*
 * BiliPocket · 哔哩口袋 —— Switch 原生客户端
 * ------------------------------------------------------------------
 * 纯原生：不加载网页、不跑 HTML。像素自己画，视频自己解。
 *
 * 横屏 1280×720：左侧图标栏 + 顶栏 + 内容区（4×3 卡片）
 * 竖屏 720×1280：整块顺时针旋转 90° 铺满屏幕；推荐页整屏单条上下滑（抖音式），
 *                其余页固定顶栏 + 可滚动列表 + 底部标签栏
 *
 * 触摸：滑（推荐页换条 / 列表滚动）、点卡片、拖进度条与音量、点底栏与顶栏
 * 按键：十字移动 · A 确定 · B 返回 · X 横竖屏 · L/R 快退快进 · Y 调试 · + 退出
 */

#include <switch.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <sys/stat.h>

#include "gfx.h"
#include "player.h"
#include "ui.h"
#include "net.h"
#include "bili.h"

static Framebuffer g_fb;
static PadState    g_pad;
static UiState     st;
static bool        g_romfs = false;
static bool        g_net_ok = false;
static u64         g_ctl_ms = 0;
static u64         g_vol_ms = 0;   /* 音量滑条展开的计时，超时自动收起 */

static u64 now_ms(void)
{
    return armTicksToNs(svcGetSystemTick()) / 1000000ULL;
}

/* ---------------------------- 日志（出问题能查） ---------------------------- */

static void log_line(const char *fmt, ...)
{
    FILE *f = fopen("sdmc:/switch/bilipocket/boot.log", "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

/* ---------------------------- 视频 ---------------------------- */

#define NV_VID 12
#define L_VID_W 800
#define L_VID_H 450

static const char *clip_for(int idx)
{
    return (idx % 12 == 1) ? "clipv.mp4" : "clipw.mp4";
}

/* 按画布布局把视频摆进画布：横屏塞进 800×450 框内居中，竖屏铺满宽度 */
static void layout_video(void)
{
    if (!g_pl.open) return;
    int vw = g_pl.vw > 0 ? g_pl.vw : 16;
    int vh = g_pl.vh > 0 ? g_pl.vh : 9;
    int dx, dy, dw, dh;
    if (st.mode == MODE_LAND) {
        double s = fmin((double)L_VID_W / vw, (double)L_VID_H / vh);
        dw = (int)(vw * s);
        dh = (int)(vh * s);
        dx = 112 + (L_VID_W - dw) / 2;
        dy = 112 + (L_VID_H - dh) / 2;
    } else {
        dw = PW;
        dh = vh * PW / vw;
        if (dh > PH) { dh = PH; dw = vw * PH / vh; }
        dx = (PW - dw) / 2;
        dy = 0;
    }
    if (!player_relayout(dx, dy, dw, dh))
        log_line("relayout fail %dx%d", dw, dh);
}

/* ---------------------------- 联网取流（后台线程） ---------------------------- */

/* UI 在播放页读它显示当前进度，写在最前面免得各处 include */
char g_load_msg[96] = "";

#define LOAD_IDLE 0
#define LOAD_RUN  1
#define LOAD_OK   2
#define LOAD_FAIL 3

static Thread s_th;
static bool   s_th_live = false;
static volatile int s_load_state = LOAD_IDLE;
static char   s_dl_path[128] = "sdmc:/switch/bilipocket/v.mp4";
static char   s_load_err[160] = "";
static int    s_load_idx = -1;

/* 期望的显示矩形（下载期间切换横竖屏也能记住） */
static int s_box_x = 112, s_box_y = 112, s_box_w = L_VID_W, s_box_h = L_VID_H;

static void box_for_mode(void)
{
    if (st.mode == MODE_LAND) {
        s_box_x = 112; s_box_y = 112; s_box_w = L_VID_W; s_box_h = L_VID_H;
    } else {
        s_box_x = 0; s_box_y = 0; s_box_w = PW; s_box_h = PW * 9 / 16;
    }
}

static u64 s_try_ms = 0;

static long file_size(const char *p)
{
    struct stat st;
    if (stat(p, &st) != 0) return 0;
    return (long)st.st_size;
}

static void dl_progress(long long got, long long total)
{
    (void)total;   /* CDN 重定向后 Content-Length 会重算，百分比不可信，只报已下大小 */
    snprintf(g_load_msg, sizeof(g_load_msg), "正在下载 %.1f MB",
             (double)got / 1048576.0);
}

static void load_fail(const char *why)
{
    snprintf(s_load_err, sizeof(s_load_err), "%s", why);
    snprintf(g_load_msg, sizeof(g_load_msg), "取流失败");
    s_load_state = LOAD_FAIL;
    log_line("load fail: %s", why);
}

/* 后台线程：解析 → 取流 → 下载。解码仍在主线程做，避免 FFmpeg 状态跨线程 */
static void load_worker(void *arg)
{
    int idx = (int)(intptr_t)arg;
    const char *bvid = V_BVID[idx];
    if (!bvid || !bvid[0]) { load_fail("这条没有 BV 号"); return; }

    snprintf(g_load_msg, sizeof(g_load_msg), "正在解析…");
    log_line("load[%d] bvid=%s", idx, bvid);

    BiliInfo bi;
    if (!bili_resolve(bvid, &bi)) { load_fail(bili_error()); return; }
    log_line("  cid=%ld dur=%d", bi.cid, bi.dur);

    snprintf(g_load_msg, sizeof(g_load_msg), "正在取流…");
    static char url[2048];
    if (!bili_playurl(&bi, 32, url, sizeof(url))) {
        if (!bili_playurl(&bi, 16, url, sizeof(url))) { load_fail(bili_error()); return; }
    }
    log_line("  url=%.80s", url);

    remove(s_dl_path);
    if (!net_download(url, "https://www.bilibili.com", s_dl_path, dl_progress)) {
        load_fail(net_error());
        return;
    }
    log_line("  downloaded ok -> %s", s_dl_path);
    snprintf(g_load_msg, sizeof(g_load_msg), "正在解码…");
    s_load_state = LOAD_OK;
}

static void load_stop(void)
{
    if (s_th_live) {
        threadWaitForExit(&s_th);
        threadClose(&s_th);
        s_th_live = false;
    }
    s_load_state = LOAD_IDLE;
}

static void open_video(int idx)
{
    idx %= NV_VID;
    if (idx < 0) idx += NV_VID;
    if (st.page != PG_PLAY) st.prev = st.page;
    st.vid = idx;
    st.page = PG_PLAY;
    st.show_ctl = true;
    st.sy = 0;
    g_ctl_ms = now_ms();

    player_close();
    memset(g_pl_err, 0, 160);
    s_load_err[0] = '\0';
    box_for_mode();

    player_set_done();

    if (!g_net_ok) {
        log_line("net 未就绪，退回本地演示片");
        /* 退回内置演示片，至少能验证解码与播放 */
        const char *name = clip_for(idx);
        char p[192];
        if (g_romfs) {
            snprintf(p, sizeof(p), "romfs:/%s", name);
            if (player_open(p, s_box_x, s_box_y, s_box_w, s_box_h)) { layout_video(); return; }
        }
        snprintf(p, sizeof(p), "sdmc:/switch/bilipocket/videos/%s", name);
        if (player_open(p, s_box_x, s_box_y, s_box_w, s_box_h)) { layout_video(); return; }
        snprintf(p, sizeof(p), "sdmc:/switch/bilipocket/%s", name);
        player_open(p, s_box_x, s_box_y, s_box_w, s_box_h);
        layout_video();
        return;
    }

    net_cancel();      /* 上一个还在下就先叫停 */
    load_stop();
    player_set_live(); /* 告诉播放器：文件还会长，读不到就等，别当结尾 */
    s_try_ms = 0;
    s_load_idx = idx;
    snprintf(g_load_msg, sizeof(g_load_msg), "正在连接…");
    s_load_state = LOAD_RUN;
    /* libnx 4.x：threadCreate 只建对象，要再 threadStart 才真正跑 */
    if (R_FAILED(threadCreate(&s_th, load_worker, (void *)(intptr_t)idx,
                              NULL, 0x100000, 0x2C, -2)) ||
        R_FAILED(threadStart(&s_th))) {
        load_fail("线程创建失败");
        return;
    }
    s_th_live = true;
    log_line("open net idx=%d bvid=%s", idx, V_BVID[idx] ? V_BVID[idx] : "-");
}

/* 主循环每帧调一次：下载到够解码就开播，剩下的边播边下 */
static void load_poll(void)
{
    /* 文件里有半兆左右就够 FFmpeg 认出封装和轨道，先播起来 */
    if (s_load_state == LOAD_RUN && !g_pl.open && now_ms() - s_try_ms > 400) {
        if (file_size(s_dl_path) >= 512 * 1024) {
            s_try_ms = now_ms();
            if (player_open(s_dl_path, s_box_x, s_box_y, s_box_w, s_box_h)) {
                layout_video();
                log_line("live play %dx%d @%ldKB", g_pl.vw, g_pl.vh,
                         file_size(s_dl_path) / 1024);
            } else {
                log_line("live open retry: %s", g_pl_err);
            }
        }
    }

    if (s_load_state == LOAD_OK) {
        s_load_state = LOAD_IDLE;
        load_stop();
        player_set_done();          /* 后面的字节都齐了，读到文件尾就是真结束 */
        if (!g_pl.open) {
            if (player_open(s_dl_path, s_box_x, s_box_y, s_box_w, s_box_h)) {
                layout_video();
                log_line("play ok %dx%d  %s", g_pl.vw, g_pl.vh, s_dl_path);
            } else {
                snprintf(s_load_err, sizeof(s_load_err), "%s", g_pl_err);
                log_line("player_open fail: %s", g_pl_err);
            }
        }
    } else if (s_load_state == LOAD_FAIL) {
        s_load_state = LOAD_IDLE;
        load_stop();
        player_set_done();          /* 半截文件：播到断点为止 */
    }
}

static void close_video(void)
{
    if (s_load_state == LOAD_RUN) { net_cancel(); load_stop(); }
    player_close();
    player_set_done();
    st.page = (st.prev == PG_PLAY) ? PG_RECO : st.prev;
    st.sy = 0;
}

static void toggle_mode(void)
{
    st.mode = (st.mode == MODE_LAND) ? MODE_PORT : MODE_LAND;
    st.feed_dy = 0;
    st.sy = 0;
    st.nav_focus = false;
    if (g_pl.open) layout_video();
    log_line("mode -> %s", st.mode == MODE_PORT ? "PORT" : "LAND");
}

/* ---------------------------- 触摸 ---------------------------- */

enum { DRAG_NONE = 0, DRAG_SEEK, DRAG_VOL, DRAG_FEED, DRAG_SCROLL };

static bool s_down = false;
static int  s_drag = DRAG_NONE;
static int  s_x0, s_y0, s_lx, s_ly, s_sy0;

static bool portrait_feed(void)
{
    return st.mode == MODE_PORT && st.page == PG_RECO;
}

static bool can_scroll(void)
{
    return st.mode == MODE_PORT && st.page != PG_RECO;
}

static void seek_to(int x)
{
    UiBar b;
    ui_bar(&st, &b);
    if (g_pl.dur <= 0 || b.px1 <= b.px0) return;
    double r = (double)(x - b.px0) / (double)(b.px1 - b.px0);
    if (r < 0) r = 0;
    if (r > 1) r = 1;
    player_seek_abs(r * g_pl.dur);
    st.show_ctl = true;
    g_ctl_ms = now_ms();
}

static void vol_to(int y)
{
    UiBar b;
    ui_bar(&st, &b);
    if (b.vbot <= b.vtop) return;
    double r = (double)(b.vbot - y) / (double)(b.vbot - b.vtop);
    if (r < 0) r = 0;
    if (r > 1) r = 1;
    g_pl.volume = (float)r;
    st.show_ctl = true;
    st.vol_show = 1;
    g_ctl_ms = now_ms();
    g_vol_ms = now_ms();
}

static void act(UiHit h, int x, int y)
{
    switch (h.kind) {
    case HIT_NAV:
        st.nav = h.idx;
        st.page = (Page)h.idx;
        st.sel = 0;
        st.cat = 0;
        st.sy = 0;
        st.feed_dy = 0;
        st.nav_focus = false;
        if (st.page == PG_PLAY) { st.page = PG_RECO; st.full = 0; }
        break;
    case HIT_ROTATE:
        toggle_mode();
        break;
    case HIT_LOGIN:
        st.dlg = 1;
        break;
    case HIT_AVATAR:
        st.nav = 4;
        st.page = PG_ME;
        st.sel = 0;
        break;
    case HIT_SEARCH:
        break;
    case HIT_CAT:
        st.cat = h.idx;
        st.sel = h.idx;
        break;
    case HIT_ITEM:
        if (h.idx < 0) {                    /* 点视频画面：开关控制条 */
            st.show_ctl = !st.show_ctl;
            g_ctl_ms = now_ms();
        } else if (st.page == PG_PLAY) {
            st.show_ctl = !st.show_ctl;
            g_ctl_ms = now_ms();
        } else if (st.page == PG_ME) {
            st.sel = h.idx;
            if (h.idx == 3) { st.page = PG_SET; st.sel = 0; }
            else if (h.idx == 4) { st.page = PG_ABOUT; st.sel = 0; }
        } else {
            open_video(h.idx);
        }
        break;
    case HIT_BACK:
        close_video();
        break;
    case HIT_PLAYPAUSE:
        player_toggle();
        st.show_ctl = true;
        g_ctl_ms = now_ms();
        break;
    case HIT_SEEK:
        seek_to(x);
        break;
    case HIT_VOL:
        st.vol_show = !st.vol_show;
        st.show_ctl = true;
        g_ctl_ms = now_ms();
        g_vol_ms = now_ms();
        break;
    case HIT_VOLSLIDE:
        vol_to(y);
        break;
    case HIT_FULL:
        if (st.mode == MODE_LAND && st.page == PG_PLAY) st.full = !st.full;
        else toggle_mode();
        st.show_ctl = true; g_ctl_ms = now_ms();
        break;
    case HIT_NONE:
        if (st.page == PG_PLAY) { st.show_ctl = !st.show_ctl; g_ctl_ms = now_ms(); }
        break;
    default:
        break;
    }
}

static void touch_step(void)
{
    HidTouchScreenState ts;
    memset(&ts, 0, sizeof(ts));
    size_t n = hidGetTouchScreenStates(&ts, 1);
    bool down = (n > 0 && ts.count > 0);

    int cx = 0, cy = 0;
    if (down) {
        st.touch_x = (int)ts.touches[0].x;
        st.touch_y = (int)ts.touches[0].y;
        st.touch_n = (int)ts.count;
        ui_map_touch(&st, st.touch_x, st.touch_y, &cx, &cy);
    }

    if (down && !s_down) {
        s_x0 = s_lx = cx;
        s_y0 = s_ly = cy;
        s_sy0 = st.sy;
        s_drag = DRAG_NONE;
        if (st.page == PG_PLAY && st.show_ctl) {
            UiHit h = ui_hit(&st, cx, cy);
            if (h.kind == HIT_SEEK) { s_drag = DRAG_SEEK; seek_to(cx); }
            else if (h.kind == HIT_VOLSLIDE) { s_drag = DRAG_VOL; vol_to(cy); }
        } else if (portrait_feed()) {
            s_drag = DRAG_FEED;
        } else if (can_scroll()) {
            s_drag = DRAG_SCROLL;
        }
    } else if (down && s_down) {
        if (s_drag == DRAG_SEEK) seek_to(cx);
        else if (s_drag == DRAG_VOL) vol_to(cy);
        else if (s_drag == DRAG_FEED) {
            int dy = cy - s_y0;
            if (dy > 0) dy = 0;                      /* 第一条往上顶到 0 就停 */
            if (st.sel >= NV_VID - 1 && dy < -PH) dy = -PH;
            st.feed_dy = dy;
        } else if (s_drag == DRAG_SCROLL) {
            int sy = s_sy0 + (s_y0 - cy);
            if (sy < 0) sy = 0;
            if (sy > st.sy_max) sy = st.sy_max;
            st.sy = sy;
        }
        s_lx = cx;
        s_ly = cy;
    } else if (!down && s_down) {
        if (s_drag == DRAG_FEED) {
            int dy = s_ly - s_y0;
            if (dy <= -PH * 16 / 100 && st.sel < NV_VID - 1) {
                st.sel++;
                st.feed_dy = dy + PH;                /* 新的一条从下方接着滑进来 */
            } else if (dy >= PH * 16 / 100 && st.sel > 0) {
                st.sel--;
                st.feed_dy = dy - PH;
            } else {
                st.feed_dy = 0;
            }
        } else if (s_drag == DRAG_NONE &&
                   (abs(s_lx - s_x0) + abs(s_ly - s_y0)) < 32) {
            UiHit h = ui_hit(&st, s_x0, s_y0);
            act(h, s_x0, s_y0);
        }
        s_drag = DRAG_NONE;
    }
    s_down = down;
}

/* 松手后让推荐流缓动回到 0，形成滑动吸附 */
static void feed_settle(void)
{
    if (s_down || st.feed_dy == 0) return;
    int d = st.feed_dy;
    int step = d / 3;
    if (step == 0) step = (d > 0) ? 1 : -1;
    st.feed_dy = d - step;
    if (abs(st.feed_dy) <= 2) st.feed_dy = 0;
}

/* ---------------------------- 按键 ---------------------------- */

#define NCOL_PORT 2

static void scroll_into_view(void)
{
    if (st.mode != MODE_PORT) return;
    if (st.page == PG_DYN) {
        int h = 376, gap = 20, top0 = 26;
        int top = top0 + st.sel * (h + gap) - st.sy;
        int view_h = PH - 96 - 100;
        if (top < 0) st.sy += top;
        if (top + h > view_h) st.sy += top + h - view_h;
        if (st.sy < 0) st.sy = 0;
        if (st.sy > st.sy_max) st.sy = st.sy_max;
    }
}

static void move_sel(int dx, int dy)
{
    if (st.page == PG_RECO) {
        if (st.mode == MODE_LAND) {
            int c = st.sel % 4, r = st.sel / 4;
            c = (c + dx + 4) % 4;
            r = (r + dy + 3) % 3;
            st.sel = r * 4 + c;
        } else {
            if (dy) st.sel = (st.sel + dy + NV_VID) % NV_VID;
            st.feed_dy = 0;
        }
    } else if (st.page == PG_SECT) {
        int ncol = (st.mode == MODE_LAND) ? 4 : 2;
        int nrow = (st.mode == MODE_LAND) ? 3 : 6;
        int r = st.cat / ncol, c = st.cat % ncol;
        if (dx) c = (c + dx + ncol) % ncol;
        if (dy) r = (r + dy + nrow) % nrow;
        st.cat = r * ncol + c;
        st.sel = st.cat;
    } else if (st.page == PG_DYN) {
        if (st.mode == MODE_LAND) {
            int c = st.sel % 2, r = st.sel / 2;
            c = (c + dx + 2) % 2;
            r = (r + dy + 3) % 3;
            st.sel = r * 2 + c;
        } else {
            if (dy) st.sel = (st.sel + dy + 6) % 6;
            scroll_into_view();
        }
    } else if (st.page == PG_FAV) {
        int ncol = (st.mode == MODE_LAND) ? 4 : 2;
        int nrow = (st.mode == MODE_LAND) ? 2 : 3;
        int c = st.sel % ncol, r = st.sel / ncol;
        if (dx) c = (c + dx + ncol) % ncol;
        if (dy) r = (r + dy + nrow) % nrow;
        st.sel = r * ncol + c;
        if (st.sel > 5) st.sel = 5;
    } else if (st.page == PG_ME) {
        if (dy) st.sel = (st.sel + dy + 5) % 5;
    }
}

static int sel_video(void)
{
    if (st.page == PG_SECT) return (st.cat * 3 + st.sel) % NV_VID;
    if (st.page == PG_FAV) { static const int f[6] = { 0, 3, 5, 7, 9, 10 }; return f[st.sel % 6]; }
    if (st.page == PG_DYN) { static const int d[6] = { 0, 4, 5, 7, 9, 8 }; return d[st.sel % 6]; }
    return st.sel % NV_VID;
}

static void step_keys(u64 k)
{
    if (k & HidNpadButton_Y) { st.debug = !st.debug; return; }

    if (st.dlg == 1) {                     /* 弹窗优先吃掉按键 */
        if (k & (HidNpadButton_B | HidNpadButton_A | HidNpadButton_Plus)) st.dlg = 0;
        return;
    }

    if (st.page == PG_PLAY) {
        if (k & HidNpadButton_B) { close_video(); return; }
        if (k & HidNpadButton_X) { toggle_mode(); return; }
        if (k & HidNpadButton_A) {
            player_toggle();
            st.show_ctl = true; g_ctl_ms = now_ms();
            return;
        }
        if (k & HidNpadButton_L) player_seek_rel(-10.0);
        if (k & HidNpadButton_R) player_seek_rel(10.0);
        if (k & HidNpadButton_Left)  player_seek_rel(-10.0);
        if (k & HidNpadButton_Right) player_seek_rel(10.0);
        if (k & HidNpadButton_Up) {
            g_pl.volume += 0.08f; if (g_pl.volume > 1.0f) g_pl.volume = 1.0f;
            st.show_ctl = true; st.vol_show = 1; g_ctl_ms = now_ms(); g_vol_ms = now_ms();
        }
        if (k & HidNpadButton_Down) {
            g_pl.volume -= 0.08f; if (g_pl.volume < 0.0f) g_pl.volume = 0.0f;
            st.show_ctl = true; st.vol_show = 1; g_ctl_ms = now_ms(); g_vol_ms = now_ms();
        }
        return;
    }

    /* X 在任何页面都是横竖屏切换 */
    if (k & HidNpadButton_X) { toggle_mode(); return; }

    if (k & HidNpadButton_L) { st.nav = (st.nav + 4) % 5; st.page = (Page)st.nav; st.sel = 0; st.sy = 0; }
    if (k & HidNpadButton_R) { st.nav = (st.nav + 1) % 5; st.page = (Page)st.nav; st.sel = 0; st.sy = 0; }

    if (st.nav_focus) {
        if (k & HidNpadButton_Up)   st.nav = (st.nav + 4) % 5;
        if (k & HidNpadButton_Down) st.nav = (st.nav + 1) % 5;
        if (k & HidNpadButton_A) { st.page = (Page)st.nav; st.nav_focus = false; st.sel = 0; }
        if (k & HidNpadButton_Right) st.nav_focus = false;
        return;
    }

    int dx = 0, dy = 0;
    if (k & HidNpadButton_Left)  dx = -1;
    if (k & HidNpadButton_Right) dx = 1;
    if (k & HidNpadButton_Up)    dy = -1;
    if (k & HidNpadButton_Down)  dy = 1;
    if (dx || dy) {
        if (st.mode == MODE_LAND && dx < 0 && st.page == PG_RECO && (st.sel % 4) == 0) {
            st.nav_focus = true;                 /* 最左列再往左：把焦点交给侧栏 */
            return;
        }
        move_sel(dx, dy);
    }

    if (k & HidNpadButton_A) {
        if (st.page == PG_ME) {
            if (st.sel == 3) { st.page = PG_SET; st.sel = 0; }
            else if (st.sel == 4) { st.page = PG_ABOUT; st.sel = 0; }
            return;
        }
        open_video(sel_video());
    }
    if (k & HidNpadButton_B) {
        if (st.page == PG_SET || st.page == PG_ABOUT) { st.page = PG_ME; st.sel = 0; return; }
        if (st.page != PG_RECO) { st.nav = 0; st.page = PG_RECO; st.sel = 0; st.sy = 0; }
    }
}

/* ---------------------------- 主循环 ---------------------------- */

int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    g_romfs = R_SUCCEEDED(romfsInit());
    if (!font_load("romfs:/font.bin")) {
        consoleInit(NULL);
        printf("字体加载失败：romfs 没打包进去？\n");
        consoleUpdate(NULL);
        svcSleepThread(3000000000ULL);
        consoleExit(NULL);
        return 1;
    }
    /* 缓存目录：日志和下载的片源都放这里 */
    mkdir("sdmc:/switch/bilipocket", 0777);

    log_line("==== boot %s ====", "1.6.1");
    log_line("romfs %d  font %s", g_romfs ? 1 : 0, font_status());

    g_net_ok = net_init();
    log_line("net %s %s", g_net_ok ? "ok" : "fail", g_net_ok ? "" : net_error());

    if (R_FAILED(framebufferCreate(&g_fb, nwindowGetDefault(), SCR_W, SCR_H,
                                   PIXEL_FORMAT_RGBA_8888, 2)))
        return 1;
    framebufferMakeLinear(&g_fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    hidInitializeTouchScreen();

    memset(&st, 0, sizeof(st));
    st.mode = MODE_LAND;
    st.page = PG_RECO;
    st.prev = PG_RECO;
    st.nav = 0;
    st.sel = 0;
    st.show_ctl = true;
    st.logged = false;

    while (appletMainLoop()) {
        padUpdate(&g_pad);
        u64 k = padGetButtonsDown(&g_pad);
        if (k & HidNpadButton_Plus) break;

        step_keys(k);
        touch_step();
        feed_settle();

        load_poll();
        if (st.page == PG_PLAY) {
            player_step();
            if (st.show_ctl && now_ms() - g_ctl_ms > 5000) { st.show_ctl = false; st.vol_show = 0; }
            if (st.vol_show && now_ms() - g_vol_ms > 2000) st.vol_show = 0;
        }

        ui_draw(&st);
        present(&g_fb, st.mode == MODE_PORT);
        svcSleepThread(16000000ULL);
    }

    if (s_load_state == LOAD_RUN) { net_cancel(); load_stop(); }
    player_close();
    net_exit();
    framebufferClose(&g_fb);
    if (g_romfs) romfsExit();
    return 0;
}
