/*
 * BiliPocket · 哔哩口袋 —— Switch 原生客户端原型（libnx + FFmpeg）
 * ------------------------------------------------------------------
 * 纯原生：不加载网页、不跑 HTML。像素自己画，视频自己解。
 *
 * 横屏 1280×720：左侧图标栏 + 顶栏 + 4×3 宫格
 * 竖屏 720×1280：整块顺时针旋转 90° 铺满屏幕，视频号式 + 底部操作栏
 *
 * 触摸：卡片、按钮、进度条、音量条都能点 / 拖
 * 按键：十字移动焦点 · A 确定/暂停 · B 返回 · X 横竖屏 · L/R 快退快进 · Y 调试信息 · + 退出
 */

#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "gfx.h"
#include "player.h"

#define SCR_W 1280
#define SCR_H 720
#define PW    720
#define PH    1280

#define ITEM_COUNT 12

/* ---------------- 文案 ---------------- */

static const char *TITLES[ITEM_COUNT] = {
    "把 Switch 的散热改到极限，风扇换成笔记本的",
    "竖屏片源 · 9:16 演示样例",
    "横屏片源 · 16:9 演示样例",
    "掌机续航翻倍？这块电池我换了三次",
    "拆了十二台机子，聊聊摇杆漂移的真相",
    "两千块的掌机能不能跑 3A，我试了",
    "霍尔摇杆改装，全程手把手",
    "从零做一个 Switch 主题的桌面摆件",
    "地铁通勤党必看，掌机收纳包横评",
    "我用一个月把老掌机救回来了",
    "掌机屏幕素质对比，肉眼能看出来吗",
    "折腾党的自我修养：从拆机到封箱",
};

static const char *UPS[ITEM_COUNT] = {
    "硬核老张", "演示片源", "演示片源", "拆机阿伟", "手柄研究所",
    "掌机日记", "焊台老李", "手工小满", "通勤党", "修机铺",
    "屏幕研究室", "折腾日记",
};

static const char *METAS[ITEM_COUNT] = {
    "128.4 万播放 · 1.2 万弹幕 · 昨天 21:30",
    "9.9 万播放 · 862 弹幕 · 3 天前",
    "18.2 万播放 · 1100 弹幕 · 5 天前",
    "64.7 万播放 · 5600 弹幕 · 昨天 12:04",
    "31.5 万播放 · 2300 弹幕 · 2 天前",
    "93.1 万播放 · 8400 弹幕 · 4 天前",
    "27.8 万播放 · 1900 弹幕 · 昨天 19:11",
    "12.6 万播放 · 903 弹幕 · 6 天前",
    "43.2 万播放 · 3100 弹幕 · 3 天前",
    "8.4 万播放 · 512 弹幕 · 1 周前",
    "22.9 万播放 · 1400 弹幕 · 2 天前",
    "15.3 万播放 · 1100 弹幕 · 5 天前",
};

static const char *DURS[ITEM_COUNT] = {
    "12:48", "00:08", "00:08", "08:21", "15:02", "21:36",
    "10:12", "06:45", "13:58", "09:04", "11:33", "07:20",
};

static const u32 COVER_TOP[ITEM_COUNT] = {
    RGBA(0x2A, 0x1F, 0x4A, 0xFF), RGBA(0x10, 0x2A, 0x2E, 0xFF), RGBA(0x2C, 0x14, 0x22, 0xFF),
    RGBA(0x1A, 0x22, 0x3C, 0xFF), RGBA(0x2E, 0x24, 0x12, 0xFF), RGBA(0x14, 0x2A, 0x1E, 0xFF),
    RGBA(0x26, 0x18, 0x30, 0xFF), RGBA(0x10, 0x20, 0x30, 0xFF), RGBA(0x30, 0x1A, 0x1A, 0xFF),
    RGBA(0x18, 0x1A, 0x2C, 0xFF), RGBA(0x22, 0x1C, 0x10, 0xFF), RGBA(0x1C, 0x24, 0x18, 0xFF),
};
static const u32 COVER_BOT[ITEM_COUNT] = {
    RGBA(0x0B, 0x0B, 0x10, 0xFF), RGBA(0x06, 0x14, 0x18, 0xFF), RGBA(0x16, 0x08, 0x12, 0xFF),
    RGBA(0x08, 0x0E, 0x1E, 0xFF), RGBA(0x18, 0x12, 0x06, 0xFF), RGBA(0x06, 0x16, 0x10, 0xFF),
    RGBA(0x14, 0x0A, 0x1A, 0xFF), RGBA(0x06, 0x10, 0x18, 0xFF), RGBA(0x1A, 0x0C, 0x0C, 0xFF),
    RGBA(0x0A, 0x0C, 0x18, 0xFF), RGBA(0x12, 0x0E, 0x06, 0xFF), RGBA(0x0E, 0x12, 0x0A, 0xFF),
};

/* ---------------- 状态 ---------------- */

typedef enum { MODE_LAND, MODE_PORT } Mode;
typedef enum { PAGE_HOME, PAGE_PLAY } Page;

static Mode g_mode = MODE_LAND;
static Page g_page = PAGE_HOME;
static int  g_focus = 0;
static int  g_feed = 0;
static bool g_show_ctl = true;
static u64  g_ctl_ms = 0;
static bool g_romfs = false;
static bool g_debug = false;
static int  g_font_ok = 0;

static Framebuffer g_fb;
static PadState g_pad;

static u64 now_ms(void)
{
    return armTicksToNs(svcGetSystemTick()) / 1000000ULL;
}

typedef struct { int x, y, w, h; } Rect;

static bool in_rect(Rect r, int px, int py)
{
    return px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h;
}

static Rect R(int x, int y, int w, int h)
{
    Rect r = { x, y, w, h };
    return r;
}

/* ---------------- 图标 ---------------- */

static void icon_home(int cx, int cy, int s, u32 c)
{
    int half = s / 2;
    for (int i = 0; i < half; i++) {
        int w = (i + 1) * s / half;
        fill_rect(cx - w / 2, cy - half + i, w, 1, c);
    }
    fill_round(cx - s / 3, cy - 2, s / 3 * 2, s / 2, 3, c);
}

static void icon_grid(int cx, int cy, int s, u32 c)
{
    int gap = s / 8;
    int w = (s - gap) / 2;
    int x0 = cx - s / 2, y0 = cy - s / 2;
    fill_round(x0, y0, w, w, 3, c);
    fill_round(x0 + w + gap, y0, w, w, 3, c);
    fill_round(x0, y0 + w + gap, w, w, 3, c);
    fill_round(x0 + w + gap, y0 + w + gap, w, w, 3, c);
}

static void icon_play(int cx, int cy, int s, u32 c)
{
    stroke_circle(cx, cy, s / 2, 2, c);
    for (int i = 0; i < s / 2 - 3; i++) {
        int h = (s / 2 - 3 - i);
        fill_rect(cx - s / 8 + i, cy - h, 2, h * 2, c);
    }
}

static void icon_bookmark(int cx, int cy, int s, u32 c)
{
    int w = s * 2 / 3, h = s;
    fill_round(cx - w / 2, cy - h / 2, w, h, 3, c);
    for (int i = 0; i < w / 3; i++)
        fill_rect(cx - w / 6 + i, cy + h / 2 - i, w / 3 - i * 2, 1, 0x00000000);
}

static void icon_user(int cx, int cy, int s, u32 c)
{
    fill_circle(cx, cy - s / 5, s / 5, c);
    fill_round(cx - s / 2 + 2, cy + 1, s - 4, s / 2, s / 4, c);
}

static void icon_rotate(int cx, int cy, int s, u32 c)
{
    stroke_circle(cx, cy, s / 2, 3, c);
    fill_rect(cx + s / 2 - 5, cy - s / 2 - 1, 7, 7, c);
}

/* ---------------- 横屏：侧栏 + 顶栏 ---------------- */

static const char *NAV_TEXT[5] = {"推荐", "分区", "动态", "收藏", "我的"};

static void draw_sidebar(void)
{
    fill_rect(0, 0, 96, SCR_H, RGBA(0x0E, 0x0E, 0x14, 0xFF));
    fill_rect(95, 0, 1, SCR_H, C_LINE);

    for (int i = 0; i < 5; i++) {
        int cy = 128 + i * 96;
        bool on = (i == 0);
        u32 col = on ? C_PINK : C_TX2;
        int cx = 48;
        if (i == 0) icon_home(cx, cy - 10, 26, col);
        else if (i == 1) icon_grid(cx, cy - 10, 24, col);
        else if (i == 2) icon_play(cx, cy - 10, 24, col);
        else if (i == 3) icon_bookmark(cx, cy - 10, 22, col);
        else icon_user(cx, cy - 10, 24, col);
        text_center(cx, cy + 14, 15, col, NAV_TEXT[i]);
    }
}

static void draw_topbar(void)
{
    fill_rect(96, 0, SCR_W - 96, 88, RGBA(0x12, 0x12, 0x1A, 0xFF));
    fill_rect(96, 87, SCR_W - 96, 1, C_LINE);

    fill_round(120, 26, 36, 36, 12, C_PINK);
    fill_rect(133, 36, 8, 16, RGBA(0xFF, 0xFF, 0xFF, 0xE8));
    text(170, 26, 30, C_TX, "推荐");

    stroke_circle(1034, 44, 17, 2, C_TX2);
    fill_rect(1047, 56, 12, 3, C_TX2);

    fill_round(1074, 22, 78, 44, 22, C_PINK);
    text_center(1113, 31, 18, RGBA(0xFF, 0xFF, 0xFF, 0xFF), "登录");

    fill_circle(1186, 44, 19, C_CARD2);
    fill_circle(1186, 44, 8, C_TX2);

    fill_circle(1236, 44, 19, C_CARD2);
    icon_rotate(1236, 44, 18, C_TX2);
}

/* ---------------- 横屏：4×3 宫格 ---------------- */

#define GX 112
#define GY 108
#define GCW 272
#define GCH 185
#define GGAP 18
#define COVER_H 124

static void card_cover(int x, int y, int w, int h, int i)
{
    v_gradient(x, y, w, h, COVER_TOP[i], COVER_BOT[i]);
    int tw = text_w(DURS[i], 15) + 14;
    fill_round(x + w - tw - 8, y + h - 30, tw, 22, 6, RGBA(0, 0, 0, 0xB0));
    text(x + w - tw - 1, y + h - 28, 15, C_TX, DURS[i]);
}

static void draw_grid(void)
{
    for (int i = 0; i < ITEM_COUNT; i++) {
        int r = i / 4, c = i % 4;
        int x = GX + c * (GCW + GGAP);
        int y = GY + r * (GCH + GGAP);

        fill_round(x, y, GCW, GCH, 14, C_CARD);
        card_cover(x, y, GCW, COVER_H, i);

        text_clip(x + 12, y + 132, 17, C_TX, TITLES[i], GCW - 24);
        text_clip(x + 12, y + 156, 13, C_TX2, UPS[i], GCW - 24);

        if (i == g_focus) stroke_round(x - 4, y - 4, GCW + 8, GCH + 8, 16, 4, C_PINK);
    }
}

static void draw_land_home(void)
{
    cv_clear(C_BG);
    draw_sidebar();
    draw_topbar();
    draw_grid();
}

/* ---------------- 播放控制条 ---------------- */

static void fmt_time(char *buf, size_t n, double t)
{
    if (t < 0) t = 0;
    int s = (int)t;
    snprintf(buf, n, "%02d:%02d", s / 60, s % 60);
}

typedef struct {
    Rect play, prog, speed, vol, full;
    int  px0, px1, vtop, vbot;
} BarGeo;

static BarGeo bar_geometry(int x, int y, int w)
{
    BarGeo g;
    memset(&g, 0, sizeof(g));

    char t1[16], t2[16];
    fmt_time(t1, sizeof(t1), g_pl.pos);
    fmt_time(t2, sizeof(t2), g_pl.dur);
    int pw = text_w(t1, 15);

    g.px0 = x + 48 + pw + 22 + text_w(t2, 15);
    g.px1 = x + w - 216;
    if (g.px1 < g.px0 + 60) g.px1 = g.px0 + 60;

    g.play  = R(x - 2, y - 22, 44, 44);
    g.prog  = R(g.px0 - 12, y - 14, (g.px1 - g.px0) + 24, 28);

    int bx = x + w - 200;
    g.speed = R(bx, y - 16, 54, 32);
    g.vol   = R(bx + 84 - 18, y - 140, 36, 176);
    g.full  = R(bx + 138 - 20, y - 20, 40, 40);

    g.vtop = y - 30 - 96 + 10;
    g.vbot = y - 30 - 10;
    return g;
}

static void draw_bar(int x, int y, int w)
{
    char t1[16], t2[16];
    fmt_time(t1, sizeof(t1), g_pl.pos);
    fmt_time(t2, sizeof(t2), g_pl.dur);

    BarGeo geo = bar_geometry(x, y, w);

    fill_circle(x + 20, y, 20, RGBA(0, 0, 0, 0x90));
    if (g_pl.playing) {
        fill_rect(x + 15, y - 8, 4, 16, C_TX);
        fill_rect(x + 22, y - 8, 4, 16, C_TX);
    } else {
        for (int i = 0; i < 8; i++) {
            int h = 8 - i;
            fill_rect(x + 16 + i, y - h, 2, h * 2, C_TX);
        }
    }

    text(x + 48, y - 9, 15, C_TX, t1);
    int pw = text_w(t1, 15);
    text(x + 48 + pw + 6, y - 9, 15, C_TX2, "/");
    text(x + 48 + pw + 16, y - 9, 15, C_TX2, t2);

    fill_round(geo.px0, y - 2, geo.px1 - geo.px0, 4, 2, RGBA(0xFF, 0xFF, 0xFF, 0x38));
    double p = g_pl.dur > 0 ? g_pl.pos / g_pl.dur : 0;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    int fw = (int)((geo.px1 - geo.px0) * p);
    if (fw > 3) fill_round(geo.px0, y - 2, fw, 4, 2, C_PINK);
    fill_circle(geo.px0 + fw, y, 8, C_PINK);

    int bx = x + w - 200;
    fill_round(bx, y - 15, 54, 30, 15, RGBA(0, 0, 0, 0x90));
    text_center(bx + 27, y - 9, 15, C_TX, "1.0x");

    fill_circle(bx + 84, y, 18, RGBA(0, 0, 0, 0x90));
    fill_rect(bx + 77, y - 6, 4, 12, C_TX);
    for (int i = 0; i < 4; i++) {
        int h = 4 + i * 3;
        fill_rect(bx + 83 + i * 4, y - h / 2, 2, h, C_TX);
    }

    int vx = bx + 84, vch = 96, vbot = y - 30;
    fill_round(vx - 13, vbot - vch, 26, vch, 13, RGBA(0, 0, 0, 0x90));
    fill_round(vx - 3, vbot - vch + 10, 6, vch - 20, 3, RGBA(0xFF, 0xFF, 0xFF, 0x33));
    int fh = (int)((vch - 20) * g_pl.volume);
    if (fh > 2) fill_round(vx - 3, vbot - 10 - fh, 6, fh, 3, C_PINK);
    fill_circle(vx, vbot - 10 - fh, 7, C_TX);

    fill_circle(bx + 138, y, 18, RGBA(0, 0, 0, 0x90));
    stroke_round(bx + 130, y - 8, 14, 16, 4, 2, C_TX);
    fill_rect(bx + 127, y - 1, 3, 3, C_TX);
}

/* ---------------- 横屏播放详情 ---------------- */

#define LVX GX
#define LVY GY
#define LVW 800
#define LVH 450

static void draw_land_play(bool with_video)
{
    draw_sidebar();
    draw_topbar();

    if (!with_video) {
        fill_round(LVX, LVY, LVW, LVH, 12, C_BLACK);
        text_center(LVX + LVW / 2, LVY + LVH / 2 - 44, 24, C_TX2, "视频没打开");
        if (g_pl_err[0]) {
            char buf[200];
            snprintf(buf, sizeof(buf), "%s", g_pl_err);
            text_clip(LVX + 30, LVY + LVH / 2 - 4, 16, C_TX2, buf, LVW - 60);
        }
        text_center(LVX + LVW / 2, LVY + LVH / 2 + 40, 15, C_PINK, "按 Y 查看调试信息");
    }

    int cx = LVX + LVW + 24;
    int cw = SCR_W - cx - 24;
    fill_round(cx, LVY, cw, 470, 14, C_CARD);
    text(cx + 20, LVY + 14, 20, C_TX, "评论 1.2 万");

    const char *cmts[5] = {
        "这个风扇型号能给个链接吗，找了好久",
        "改完之后待机温度多少，我现在待机 45 度",
        "铜箔那一步建议加一层绝缘，容易短路",
        "三小时不降频，这个比我那台强太多了",
        "求个拆机工具清单，谢谢老哥",
    };
    for (int i = 0; i < 5; i++) {
        int yy = LVY + 58 + i * 64;
        fill_circle(cx + 32, yy + 12, 15, C_CARD2);
        text_clip(cx + 56, yy + 2, 15, C_TX2, cmts[i], cw - 76);
    }

    int iy = LVY + LVH + 16;
    text_clip(LVX, iy, 24, C_TX, TITLES[g_focus % ITEM_COUNT], LVW);
    text(LVX, iy + 34, 14, C_TX2, METAS[g_focus % ITEM_COUNT]);

    fill_circle(LVX + 20, iy + 78, 19, C_CARD2);
    text(LVX + 50, iy + 64, 16, C_TX, UPS[g_focus % ITEM_COUNT]);
    text(LVX + 50, iy + 86, 13, C_TX2, "42.8 万粉丝 · 182 个视频");

    fill_round(LVX + LVW - 92, iy + 62, 88, 34, 17, C_PINK);
    text_center(LVX + LVW - 48, iy + 70, 15, RGBA(0xFF, 0xFF, 0xFF, 0xFF), "+ 关注");

    if (g_show_ctl) {
        fill_rect(LVX, LVY + LVH - 62, LVW, 62, RGBA(0, 0, 0, 0x60));
        draw_bar(LVX + 16, LVY + LVH - 30, LVW - 32);
    }
}

/* ---------------- 竖屏 ---------------- */

static Rect port_rotate_rect(void) { return R(PW - 86, 18, 68, 68); }

static void draw_port_ui(bool with_video, bool show_err)
{
    if (!with_video) {
        v_gradient(0, 0, PW, PH, RGBA(0x24, 0x10, 0x2A, 0xFF), RGBA(0x08, 0x08, 0x0E, 0xFF));
    }
    if (show_err) {
        text_center(PW / 2, PH / 2 - 70, 24, C_TX2, "视频没打开");
        if (g_pl_err[0]) {
            char buf[200];
            snprintf(buf, sizeof(buf), "%s", g_pl_err);
            text_clip(34, PH / 2 - 24, 16, C_TX2, buf, PW - 68);
        }
        text_center(PW / 2, PH / 2 + 24, 15, C_PINK, "按 Y 查看调试信息");
    }

    fill_rect(0, 0, PW, 100, RGBA(0, 0, 0, 0x44));
    const char *tabs[5] = {"关注", "推荐", "热门", "影视", "直播"};
    for (int i = 0; i < 5; i++) {
        bool on = (i == 1);
        u32 col = on ? RGBA(0xFF, 0xFF, 0xFF, 0xFF) : RGBA(0xFF, 0xFF, 0xFF, 0x9A);
        text_center(72 + i * 132, 30, 22, col, tabs[i]);
        if (on) fill_round(72 + i * 132 - 14, 62, 28, 4, 2, C_TX);
    }

    Rect rr = port_rotate_rect();
    fill_circle(rr.x + rr.w / 2, rr.y + rr.h / 2, 26, RGBA(0, 0, 0, 0x60));
    icon_rotate(rr.x + rr.w / 2, rr.y + rr.h / 2, 24, C_TX);

    fill_rect(0, 1000, PW, 160, RGBA(0, 0, 0, 0x40));
    text(28, 1008, 18, RGBA(0xFF, 0xFF, 0xFF, 0xC8), "@演示片源");
    text_clip(28, 1038, 26, C_TX, TITLES[g_feed % ITEM_COUNT], PW - 56);
    text(28, 1078, 14, RGBA(0xFF, 0xFF, 0xFF, 0x99), METAS[g_feed % ITEM_COUNT]);

    fill_circle(40, 1120, 12, RGBA(0, 0, 0, 0x60));
    text(58, 1110, 16, C_TX, "8321");
    fill_circle(148, 1120, 12, RGBA(0, 0, 0, 0x60));
    text(166, 1110, 16, C_TX, "评论区");

    if (g_show_ctl) {
        fill_rect(0, 1150, PW, 62, RGBA(0, 0, 0, 0x50));
        draw_bar(20, 1180, PW - 40);
    }

    fill_rect(0, PH - 128, PW, 128, RGBA(0x0B, 0x0B, 0x10, 0xE6));
    fill_rect(0, PH - 128, PW, 1, C_LINE);
    for (int i = 0; i < 5; i++) {
        int cx = 72 + i * 144;
        bool on = (i == 0);
        u32 col = on ? C_PINK : C_TX2;
        if (i == 0) icon_home(cx, PH - 88, 24, col);
        else if (i == 1) icon_grid(cx, PH - 88, 22, col);
        else if (i == 2) icon_play(cx, PH - 88, 22, col);
        else if (i == 3) icon_bookmark(cx, PH - 88, 20, col);
        else icon_user(cx, PH - 88, 22, col);
        text_center(cx, PH - 52, 14, col, NAV_TEXT[i]);
    }
}

/* ---------------- 调试面板 ---------------- */

static void draw_debug(void)
{
    int w = 780, h = 216, x = 20, y = 20;
    if (g_mode == MODE_PORT) { w = PW - 40; x = 20; h = 250; y = 118; }
    fill_round(x, y, w, h, 12, RGBA(0, 0, 0, 0xD8));
    stroke_round(x, y, w, h, 12, 2, C_PINK);

    char l[5][220];
    snprintf(l[0], sizeof(l[0]), "romfs %s  font %s:%s  mode %s  page %s",
             g_romfs ? "OK" : "FAIL", g_font_ok ? "OK" : "FAIL", font_status(),
             g_mode == MODE_PORT ? "PORT" : "LAND", g_page == PAGE_PLAY ? "PLAY" : "HOME");
    snprintf(l[1], sizeof(l[1]), "open %d  playing %d  audio %d  frames %d",
             g_pl.open, g_pl.playing, g_pl.has_audio, player_frames());
    snprintf(l[2], sizeof(l[2]), "video %dx%d  dur %.1f  pos %.2f  vol %.2f",
             g_pl.vw, g_pl.vh, g_pl.dur, g_pl.pos, g_pl.volume);
    snprintf(l[3], sizeof(l[3]), "path %s", g_pl.path[0] ? g_pl.path : "-");
    snprintf(l[4], sizeof(l[4]), "err  %s", g_pl_err[0] ? g_pl_err : "-");

    for (int i = 0; i < 5; i++)
        text_clip(x + 16, y + 14 + i * 38, 17, (i == 4 && g_pl_err[0]) ? C_PINK : C_TX, l[i], w - 32);
}

/* ---------------- 播放控制 ---------------- */

static bool try_open(const char *name, int dx, int dy, int dw, int dh)
{
    static char path[128];
    if (g_romfs) {
        snprintf(path, sizeof(path), "romfs:/%s", name);
        if (player_open(path, dx, dy, dw, dh)) return true;
    }
    snprintf(path, sizeof(path), "sdmc:/switch/bilipocket/videos/%s", name);
    if (player_open(path, dx, dy, dw, dh)) return true;
    return false;
}

static void start_play(void)
{
    g_page = PAGE_PLAY;
    if (g_mode == MODE_LAND) {
        try_open("clipw.mp4", LVX, LVY, LVW, LVH);
    } else {
        if (g_feed % ITEM_COUNT == 1) try_open("clipv.mp4", 0, 0, PW, PH);
        else try_open("clipw.mp4", 0, (PH - 405) / 2, PW, 405);
    }
    g_show_ctl = true;
    g_ctl_ms = now_ms();
}

static void stop_play(void)
{
    player_close();
    g_page = PAGE_HOME;
}

static void toggle_ctl(void)
{
    g_show_ctl = !g_show_ctl;
    g_ctl_ms = now_ms();
}

/* ---------------- 触摸 ---------------- */

typedef enum { DRAG_NONE, DRAG_PROG, DRAG_VOL, DRAG_SWIPE } DragKind;

static bool     s_down = false;
static int      s_x0, s_y0, s_lx, s_ly;
static DragKind s_drag = DRAG_NONE;

static void map_touch(int sx, int sy, int *cx, int *cy)
{
    if (g_mode == MODE_PORT) {
        *cx = sy;
        *cy = (PH - 1) - sx;
    } else {
        *cx = sx;
        *cy = sy;
    }
}

static BarGeo cur_bar_geo(void)
{
    if (g_mode == MODE_LAND) return bar_geometry(LVX + 16, LVY + LVH - 30, LVW - 32);
    return bar_geometry(20, 1180, PW - 40);
}

static void seek_by_x(BarGeo geo, int x)
{
    if (g_pl.dur <= 0) return;
    double r = (double)(x - geo.px0) / (double)(geo.px1 - geo.px0);
    if (r < 0) r = 0;
    if (r > 1) r = 1;
    player_seek_abs(r * g_pl.dur);
    g_show_ctl = true;
    g_ctl_ms = now_ms();
}

static void vol_by_y(BarGeo geo, int y)
{
    double r = (double)(geo.vbot - y) / (double)(geo.vbot - geo.vtop);
    if (r < 0) r = 0;
    if (r > 1) r = 1;
    g_pl.volume = (float)r;
    g_show_ctl = true;
    g_ctl_ms = now_ms();
}

static void tap_land_home(int x, int y)
{
    if (in_rect(R(1216, 24, 42, 42), x, y)) { g_mode = MODE_PORT; g_feed = 0; start_play(); return; }

    for (int i = 0; i < 5; i++)
        if (in_rect(R(0, 128 + i * 96 - 46, 96, 92), x, y)) return;

    for (int i = 0; i < ITEM_COUNT; i++) {
        int r = i / 4, c = i % 4;
        if (in_rect(R(GX + c * (GCW + GGAP), GY + r * (GCH + GGAP), GCW, GCH), x, y)) {
            g_focus = i;
            start_play();
            return;
        }
    }
}

static void tap_land_play(int x, int y)
{
    if (g_show_ctl) {
        BarGeo geo = cur_bar_geo();
        if (in_rect(geo.play, x, y))  { player_toggle(); g_show_ctl = true; g_ctl_ms = now_ms(); return; }
        if (in_rect(geo.speed, x, y)) return;
        if (in_rect(geo.full, x, y))  { g_mode = MODE_PORT; start_play(); return; }
        if (in_rect(geo.prog, x, y))  { seek_by_x(geo, x); return; }
    }
    if (in_rect(R(LVX, LVY, LVW, LVH), x, y)) { toggle_ctl(); return; }
    if (in_rect(R(1216, 24, 42, 42), x, y)) { g_mode = MODE_PORT; start_play(); }
}

static void tap_port(int x, int y)
{
    if (in_rect(port_rotate_rect(), x, y)) { stop_play(); g_mode = MODE_LAND; return; }

    if (g_show_ctl) {
        BarGeo geo = cur_bar_geo();
        if (in_rect(geo.play, x, y)) { player_toggle(); g_show_ctl = true; g_ctl_ms = now_ms(); return; }
        if (in_rect(geo.full, x, y)) { stop_play(); g_mode = MODE_LAND; return; }
        if (in_rect(geo.prog, x, y)) { seek_by_x(geo, x); return; }
    }

    if (y < PH - 140) { toggle_ctl(); return; }

    for (int i = 0; i < 5; i++)
        if (in_rect(R(72 + i * 144 - 72, PH - 128, 144, 128), x, y)) return;
}

static void tap_at(int x, int y)
{
    if (g_mode == MODE_LAND) {
        if (g_page == PAGE_HOME) tap_land_home(x, y);
        else tap_land_play(x, y);
    } else {
        tap_port(x, y);
    }
}

static void touch_step(void)
{
    HidTouchScreenState st;
    memset(&st, 0, sizeof(st));
    size_t n = hidGetTouchScreenStates(&st, 1);
    bool down = (n > 0 && st.count > 0);

    int cx = 0, cy = 0;
    if (down) map_touch((int)st.touches[0].x, (int)st.touches[0].y, &cx, &cy);

    if (down && !s_down) {
        s_x0 = s_lx = cx;
        s_y0 = s_ly = cy;
        s_drag = DRAG_NONE;

        if (g_page == PAGE_PLAY && g_show_ctl) {
            BarGeo geo = cur_bar_geo();
            if (in_rect(geo.prog, cx, cy)) { s_drag = DRAG_PROG; seek_by_x(geo, cx); }
            else if (in_rect(geo.vol, cx, cy) && g_mode == MODE_LAND) { s_drag = DRAG_VOL; vol_by_y(geo, cy); }
        }
    } else if (down && s_down) {
        if (s_drag == DRAG_NONE && abs(cx - s_x0) + abs(cy - s_y0) > 26) {
            if (g_mode == MODE_PORT && abs(cy - s_y0) > abs(cx - s_x0)) s_drag = DRAG_SWIPE;
        }
        if (s_drag == DRAG_PROG) seek_by_x(cur_bar_geo(), cx);
        else if (s_drag == DRAG_VOL) vol_by_y(cur_bar_geo(), cy);
        s_lx = cx;
        s_ly = cy;
    } else if (!down && s_down) {
        if (s_drag == DRAG_NONE && abs(s_lx - s_x0) + abs(s_ly - s_y0) < 30)
            tap_at(s_x0, s_y0);
        else if (s_drag == DRAG_SWIPE) {
            int dy = s_ly - s_y0;
            if (dy < -90)      { g_feed = (g_feed + 1) % ITEM_COUNT; stop_play(); start_play(); }
            else if (dy > 90)  { g_feed = (g_feed + ITEM_COUNT - 1) % ITEM_COUNT; stop_play(); start_play(); }
        }
        s_drag = DRAG_NONE;
    }
    s_down = down;
}

/* ---------------- 按键 ---------------- */

static void step_input(u64 k)
{
    if (k & HidNpadButton_Y) { g_debug = !g_debug; return; }

    if (g_page == PAGE_PLAY) {
        if (k & HidNpadButton_B) { stop_play(); return; }
        if (k & HidNpadButton_A) { player_toggle(); g_show_ctl = true; g_ctl_ms = now_ms(); }
        if (k & HidNpadButton_L) player_seek_rel(-10.0);
        if (k & HidNpadButton_R) player_seek_rel(10.0);
        if (k & HidNpadButton_Up) {
            g_pl.volume += 0.08f; if (g_pl.volume > 1.0f) g_pl.volume = 1.0f;
            g_show_ctl = true; g_ctl_ms = now_ms();
        }
        if (k & HidNpadButton_Down) {
            g_pl.volume -= 0.08f; if (g_pl.volume < 0.0f) g_pl.volume = 0.0f;
            g_show_ctl = true; g_ctl_ms = now_ms();
        }
        if (k & HidNpadButton_X) { stop_play(); g_mode = (g_mode == MODE_LAND) ? MODE_PORT : MODE_LAND; }
        return;
    }

    if (g_mode == MODE_LAND) {
        int r = g_focus / 4, c = g_focus % 4;
        if (k & HidNpadButton_Left)  c = (c + 3) % 4;
        if (k & HidNpadButton_Right) c = (c + 1) % 4;
        if (k & HidNpadButton_Up)    r = (r + 2) % 3;
        if (k & HidNpadButton_Down)  r = (r + 1) % 3;
        g_focus = r * 4 + c;
        if (k & HidNpadButton_A) start_play();
        if (k & HidNpadButton_X) { g_mode = MODE_PORT; g_feed = 0; start_play(); }
    } else {
        if (k & HidNpadButton_Up)   { g_feed = (g_feed + ITEM_COUNT - 1) % ITEM_COUNT; stop_play(); start_play(); }
        if (k & HidNpadButton_Down) { g_feed = (g_feed + 1) % ITEM_COUNT; stop_play(); start_play(); }
        if (k & HidNpadButton_A)    { if (g_page == PAGE_PLAY) player_toggle(); else start_play(); }
        if (k & HidNpadButton_X)    { stop_play(); g_mode = MODE_LAND; }
    }
}

/* ---------------- 主循环 ---------------- */

int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    g_romfs = R_SUCCEEDED(romfsInit());
    /* 字体：优先系统共享字体（运行时栅格化），拿不到才退回 romfs 点阵 */
    g_font_ok = font_load("romfs:/font.bin") ? 1 : 0;
    printf("字体来源：%s\n", font_status());
    if (!g_font_ok) {
        consoleInit(NULL);
        printf("font.bin 加载失败：romfs 没打包进去？\n");
        consoleUpdate(NULL);
        svcSleepThread(3000000000ULL);
        consoleExit(NULL);
        return 1;
    }

    if (R_FAILED(framebufferCreate(&g_fb, nwindowGetDefault(), SCR_W, SCR_H,
                                   PIXEL_FORMAT_RGBA_8888, 2)))
        return 1;
    framebufferMakeLinear(&g_fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    hidInitializeTouchScreen();

    Canvas cv;
    bool rot = false;

    while (appletMainLoop()) {
        padUpdate(&g_pad);
        u64 k = padGetButtonsDown(&g_pad);
        if (k & HidNpadButton_Plus) break;

        step_input(k);
        touch_step();

        rot = (g_mode == MODE_PORT);
        cv_begin(&cv, rot ? PW : SCR_W, rot ? PH : SCR_H);

        if (g_page == PAGE_PLAY) {
            cv_clear(C_BLACK);
            player_step();
            bool vid = g_pl.open;
            if (rot) draw_port_ui(vid, !vid);
            else     draw_land_play(vid);
            if (g_show_ctl && now_ms() - g_ctl_ms > 5000) g_show_ctl = false;
        } else {
            if (rot) { cv_clear(C_BLACK); draw_port_ui(false, false); }
            else       draw_land_home();
        }

        if (g_debug) draw_debug();

        present(&g_fb, rot);
        svcSleepThread(16000000ULL);
    }

    player_close();
    framebufferClose(&g_fb);
    if (g_romfs) romfsExit();
    return 0;
}
