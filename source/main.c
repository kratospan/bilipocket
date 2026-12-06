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

#include "gfx.h"
#include "player.h"
#include "ui.h"

static Framebuffer g_fb;
static PadState    g_pad;
static UiState     st;
static bool        g_romfs = false;
static u64         g_ctl_ms = 0;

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

static bool try_open(const char *name, int dx, int dy, int dw, int dh)
{
    char p[192];
    if (g_romfs) {
        snprintf(p, sizeof(p), "romfs:/%s", name);
        if (player_open(p, dx, dy, dw, dh)) return true;
    }
    snprintf(p, sizeof(p), "sdmc:/switch/bilipocket/videos/%s", name);
    if (player_open(p, dx, dy, dw, dh)) return true;
    snprintf(p, sizeof(p), "sdmc:/switch/bilipocket/%s", name);
    return player_open(p, dx, dy, dw, dh);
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

    /* 先用占位尺寸打开（此时还不知道片源分辨率），随后 layout_video 精确摆位 */
    int dx = 112, dy = 112, dw = L_VID_W, dh = L_VID_H;
    if (st.mode == MODE_PORT) { dx = 0; dy = 0; dw = PW; dh = PW * 9 / 16; }
    const char *name = clip_for(idx);
    bool ok = try_open(name, dx, dy, dw, dh);
    if (ok) layout_video();
    log_line("open %s -> %d  %dx%d  (%s)  err=%s", name, ok ? 1 : 0,
             g_pl.vw, g_pl.vh, g_pl.path, g_pl_err);
}

static void close_video(void)
{
    player_close();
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
    g_ctl_ms = now_ms();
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
        if (st.page == PG_PLAY) st.page = PG_RECO;
        break;
    case HIT_ROTATE:
        toggle_mode();
        break;
    case HIT_LOGIN:
        st.logged = true;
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
        vol_to(y);
        break;
    case HIT_FULL:
        toggle_mode();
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
            else if (h.kind == HIT_VOL) { s_drag = DRAG_VOL; vol_to(cy); }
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
            st.show_ctl = true; g_ctl_ms = now_ms();
        }
        if (k & HidNpadButton_Down) {
            g_pl.volume -= 0.08f; if (g_pl.volume < 0.0f) g_pl.volume = 0.0f;
            st.show_ctl = true; g_ctl_ms = now_ms();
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
        if (st.page == PG_ME) return;
        open_video(sel_video());
    }
    if (k & HidNpadButton_B) {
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
    log_line("==== boot %s ====", "1.5.4");
    log_line("romfs %d  font %s", g_romfs ? 1 : 0, font_status());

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

        if (st.page == PG_PLAY) {
            player_step();
            if (st.show_ctl && now_ms() - g_ctl_ms > 5000) st.show_ctl = false;
        }

        ui_draw(&st);
        present(&g_fb, st.mode == MODE_PORT);
        svcSleepThread(16000000ULL);
    }

    player_close();
    framebufferClose(&g_fb);
    if (g_romfs) romfsExit();
    return 0;
}
