/* ui.c —— 全部页面的绘制与命中的唯一来源（不含任何 libnx 服务调用） */
#include "ui.h"
#include "gfx.h"
#include "player.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

/* ============================ 内容 ============================ */

#define NV 12

typedef struct { const char *t, *up, *meta, *dur; u32 c0, c1; } Vid;

static const Vid V[NV] = {
    { "把 Switch 的散热改到极限，风扇换成笔记本的", "硬核老张", "128.4 万播放 · 1.2 万弹幕 · 昨天", "12:48",
      RGBA(0x3A, 0x1F, 0x4A, 0xFF), RGBA(0x14, 0x0A, 0x18, 0xFF) },
    { "竖屏片源 · 9:16 演示样例", "演示片源", "9.9 万播放 · 862 弹幕 · 3 天前", "00:08",
      RGBA(0x10, 0x2A, 0x2E, 0xFF), RGBA(0x06, 0x14, 0x18, 0xFF) },
    { "横屏片源 · 16:9 演示样例", "演示片源", "18.2 万播放 · 1100 弹幕 · 5 天前", "00:08",
      RGBA(0x2C, 0x14, 0x22, 0xFF), RGBA(0x16, 0x08, 0x12, 0xFF) },
    { "掌机续航翻倍？这块电池我换了三次", "拆机阿伟", "64.7 万播放 · 5600 弹幕 · 昨天", "08:21",
      RGBA(0x1A, 0x22, 0x3C, 0xFF), RGBA(0x08, 0x0E, 0x1E, 0xFF) },
    { "拆了十二台机子，聊聊摇杆漂移的真相", "手柄研究所", "31.5 万播放 · 2300 弹幕 · 2 天前", "15:02",
      RGBA(0x2E, 0x24, 0x12, 0xFF), RGBA(0x18, 0x12, 0x06, 0xFF) },
    { "两千块的掌机能不能跑 3A，我试了", "掌机日记", "93.1 万播放 · 8400 弹幕 · 4 天前", "21:36",
      RGBA(0x14, 0x2A, 0x1E, 0xFF), RGBA(0x06, 0x16, 0x10, 0xFF) },
    { "霍尔摇杆改装，全程手把手", "焊台老李", "27.8 万播放 · 1900 弹幕 · 昨天", "10:12",
      RGBA(0x26, 0x18, 0x30, 0xFF), RGBA(0x14, 0x0A, 0x1A, 0xFF) },
    { "从零做一个 Switch 主题的桌面摆件", "手工小满", "12.6 万播放 · 903 弹幕 · 6 天前", "06:45",
      RGBA(0x10, 0x20, 0x30, 0xFF), RGBA(0x06, 0x10, 0x18, 0xFF) },
    { "地铁通勤党必看，掌机收纳包横评", "通勤党", "43.2 万播放 · 3100 弹幕 · 3 天前", "13:58",
      RGBA(0x30, 0x1A, 0x1A, 0xFF), RGBA(0x1A, 0x0C, 0x0C, 0xFF) },
    { "我用一个月把老掌机救回来了", "修机铺", "8.4 万播放 · 512 弹幕 · 1 周前", "09:04",
      RGBA(0x18, 0x1A, 0x2C, 0xFF), RGBA(0x0A, 0x0C, 0x18, 0xFF) },
    { "掌机屏幕素质对比，肉眼能看出来吗", "屏幕研究室", "22.9 万播放 · 1400 弹幕 · 2 天前", "11:33",
      RGBA(0x22, 0x1C, 0x10, 0xFF), RGBA(0x12, 0x0E, 0x06, 0xFF) },
    { "折腾党的自我修养：从拆机到封箱", "折腾日记", "15.3 万播放 · 1100 弹幕 · 5 天前", "07:20",
      RGBA(0x1C, 0x24, 0x18, 0xFF), RGBA(0x0E, 0x12, 0x0A, 0xFF) },
};

static const char *NAV_TXT[5] = { "推荐", "分区", "动态", "收藏", "我的" };

/* 卡片底行用短播放量，避免和 UP 名挤在一起 */
static const char *PL[12] = {
    "128.4 万", "9.9 万", "18.2 万", "64.7 万", "31.5 万", "93.1 万",
    "27.8 万", "12.6 万", "43.2 万", "8.4 万", "22.9 万", "15.3 万"
};

static const char *CATS[8] = { "动画", "游戏", "知识", "科技", "音乐", "生活", "影视", "舞蹈" };

typedef struct { const char *up, *when, *text; } Dyn;
static const Dyn DYNS[6] = {
    { "硬核老张", "2 小时前", "风扇换成笔记本的了，待机 47 度降到 33 度，拆机细节放评论区了。" },
    { "手柄研究所", "4 小时前", "十二台机子的摇杆全拆了，漂移跟使用时长关系没想象中大，倒是灰尘影响最明显。" },
    { "掌机日记", "昨天 21:40", "两千块的机器跑 3A，帧数就那样，但真的能玩，冬季通勤有救了。" },
    { "手工小满", "昨天 18:02", "桌面摆件做完啦，剩下的边角料还够做一个小底座，要不要再开一版。" },
    { "修机铺", "2 天前", "老掌机救回来了，换屏换电池加清灰，一共花了不到一百。" },
    { "通勤党", "3 天前", "把市面上能买到的收纳包都塞进同一个背包试了一遍，结论在视频里。" },
};

static const int FAV_IDX[6] = { 0, 3, 5, 7, 9, 10 };

/* ============================ 小工具 ============================ */

#define PINK  C_PINK
#define TX    C_TX
#define TX2   C_TX2

static void txt(int x, int y, int s, u32 c, const char *t) { text(x, y, s, c, t); }

static void pill(int x, int y, int w, int h, u32 c, const char *label, int size, u32 tc)
{
    fill_round(x, y, w, h, h / 2, c);
    text_center(x + w / 2, y + (h - size) / 2 - 2, size, tc, label);
}

/* 右下角时长角标 */
static void dur_badge(int x, int y, int w, int h, const char *dur)
{
    int tw = text_w(dur, 13) + 12;
    fill_round(x + w - tw - 6, y + h - 26, tw, 20, 5, RGBA(0, 0, 0, 0xB4));
    text(x + w - tw, y + h - 24, 13, TX, dur);
}

/* ============================ 图标 ============================ */

static void icon_home(int cx, int cy, int s, u32 c)
{
    int half = s / 2;
    for (int i = 0; i < half; i++) {
        int w = (i + 1) * s / half;
        fill_rect(cx - w / 2, cy - half + i, w, 1, c);
    }
    fill_round(cx - s / 3, cy - 1, s / 3 * 2, s / 2 - 1, 2, c);
}

static void icon_grid(int cx, int cy, int s, u32 c)
{
    int gap = s / 8, w = (s - gap) / 2;
    int x0 = cx - s / 2, y0 = cy - s / 2;
    fill_round(x0, y0, w, w, 2, c);
    fill_round(x0 + w + gap, y0, w, w, 2, c);
    fill_round(x0, y0 + w + gap, w, w, 2, c);
    fill_round(x0 + w + gap, y0 + w + gap, w, w, 2, c);
}

/* 动态：圆环里一个三角，留住空隙，不再贴着边框 */
static void icon_dyn(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    stroke_circle(cx, cy, r, 2, c);
    int bw = s * 28 / 100;                  /* 三角宽 */
    int bh = s * 46 / 100;                  /* 三角高 */
    int bx = cx - s * 12 / 100;             /* 三角底边 x */
    for (int i = 0; i < bw; i++) {
        int t = bw - 1 - i;                 /* 越靠右越尖 */
        int hh = bh * t / (bw > 1 ? bw - 1 : 1);
        if (hh <= 0) continue;
        fill_rect(bx + i, cy - hh / 2, 1, hh, c);
    }
}

/* 收藏：书签，底部 V 形凹口 */
static void icon_fav(int cx, int cy, int s, u32 c)
{
    int w = s * 74 / 100, h = s;
    if (w < 8) w = 8;
    int x0 = cx - w / 2, top = cy - h / 2, bot = cy + h / 2;
    int notch = h * 34 / 100;
    int half = w / 2;
    for (int i = 0; i < w; i++) {
        int ad = i - half; if (ad < 0) ad = -ad;
        int edge = bot - (notch * (half - ad)) / (half > 0 ? half : 1);
        int y0 = top;
        if (i == 0 || i == w - 1) y0 = top + 2;
        else if (i == 1 || i == w - 2) y0 = top + 1;
        if (edge >= y0) fill_rect(x0 + i, y0, 1, edge - y0 + 1, c);
    }
}

static void icon_me(int cx, int cy, int s, u32 c)
{
    fill_circle(cx, cy - s * 18 / 100, s * 19 / 100, c);
    int r = s * 32 / 100;
    int cyy = cy + s * 10 / 100;
    for (int dy = 0; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r) dx++;
        fill_rect(cx - dx, cyy + dy, dx * 2 + 1, 1, c);
    }
}

static void icon_search(int cx, int cy, int s, u32 c)
{
    int r = s * 42 / 100;
    stroke_circle(cx - s * 6 / 100, cy - s * 6 / 100, r, 2, c);
    for (int i = 0; i < s * 30 / 100; i++)
        fill_circle(cx + r * 7 / 10 + i, cy + r * 7 / 10 + i, 1, c);
}

static void icon_rotate(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    /* 缺口圆环 */
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= r * r && d2 >= (r - 3) * (r - 3)) {
                if (dy < 0 && dx > 0) continue;    /* 右上留口给箭头 */
                put_px(cx + dx, cy + dy, c);
            }
        }
    }
    fill_tri(cx + r - 2, cy - r - 3, cx + r + 5, cy - r + 1, cx + r - 3, cy - r + 6, c);
}

static void icon_play(int cx, int cy, int s, u32 c)
{
    int h = s, w = s * 78 / 100;
    for (int i = 0; i < w; i++) {
        int t = w - 1 - i;
        int hh = h * t / (w > 1 ? w - 1 : 1);
        if (hh <= 0) continue;
        fill_rect(cx - w / 2 + i, cy - hh / 2, 1, hh, c);
    }
}

static void icon_pause(int cx, int cy, int s, u32 c)
{
    int w = s * 14 / 100;
    fill_round(cx - s / 3, cy - s / 2, w, s, 1, c);
    fill_round(cx + s / 3 - w, cy - s / 2, w, s, 1, c);
}

static void icon_speaker(int cx, int cy, int s, u32 c)
{
    fill_rect(cx - s * 30 / 100, cy - s * 14 / 100, s * 14 / 100 + 1, s * 28 / 100, c);
    fill_tri(cx - s * 16 / 100, cy - s * 14 / 100,
             cx - s * 16 / 100, cy + s * 14 / 100,
             cx + s * 6 / 100, cy + s * 32 / 100, c);
    fill_tri(cx - s * 16 / 100, cy - s * 14 / 100,
             cx + s * 6 / 100, cy - s * 32 / 100,
             cx + s * 6 / 100, cy + s * 32 / 100, c);
    for (int i = 0; i < 3; i++) {
        int hh = s * (12 + i * 10) / 100;
        fill_rect(cx + s * (12 + i * 9) / 100, cy - hh, 2, hh * 2, c);
    }
}

static void icon_full(int cx, int cy, int s, u32 c)
{
    int r = s / 2, l = s * 34 / 100;
    fill_rect(cx - r, cy - r, l, 2, c);
    fill_rect(cx - r, cy - r, 2, l, c);
    fill_rect(cx + r - l, cy - r, l, 2, c);
    fill_rect(cx + r - 2, cy - r, 2, l, c);
    fill_rect(cx - r, cy + r - 2, l, 2, c);
    fill_rect(cx - r, cy + r - l, 2, l, c);
    fill_rect(cx + r - l, cy + r - 2, l, 2, c);
    fill_rect(cx + r - 2, cy + r - l, 2, l, c);
}

static void icon_heart(int cx, int cy, int s, u32 c)
{
    int r = s * 24 / 100;
    fill_circle(cx - s * 20 / 100, cy - s * 12 / 100, r, c);
    fill_circle(cx + s * 20 / 100, cy - s * 12 / 100, r, c);
    fill_tri(cx - s * 42 / 100, cy - s * 4 / 100,
             cx + s * 42 / 100, cy - s * 4 / 100,
             cx, cy + s * 44 / 100, c);
}

static void icon_coin(int cx, int cy, int s, u32 c)
{
    stroke_circle(cx, cy, s / 2, 2, c);
    fill_round(cx - 2, cy - s * 22 / 100, 4, s * 44 / 100, 2, c);
}

static void icon_comment(int cx, int cy, int s, u32 c)
{
    fill_round(cx - s / 2, cy - s / 2, s, s * 74 / 100, 4, c);
    fill_tri(cx - s * 22 / 100, cy + s * 12 / 100,
             cx + s * 2 / 100, cy + s * 12 / 100,
             cx - s * 18 / 100, cy + s * 40 / 100, c);
    for (int i = 0; i < 3; i++) fill_circle(cx - s * 22 / 100 + i * s * 22 / 100, cy - s * 14 / 100, 2,
                                            RGBA(0x11, 0x11, 0x18, 0xFF));
}

static void icon_share(int cx, int cy, int s, u32 c)
{
    fill_circle(cx + s * 26 / 100, cy - s * 26 / 100, 4, c);
    fill_circle(cx - s * 26 / 100, cy, 4, c);
    fill_circle(cx + s * 26 / 100, cy + s * 26 / 100, 4, c);
    for (int i = 0; i < s * 30 / 100; i++) {
        fill_circle(cx - s * 24 / 100 + i, cy - i / 2 - 2, 2, c);
        fill_circle(cx - s * 24 / 100 + i, cy + i / 2 + 2, 2, c);
    }
}

static void icon_clock(int cx, int cy, int s, u32 c)
{
    int r = s * 42 / 100;
    stroke_circle(cx, cy, r, 2, c);
    fill_rect(cx - 1, cy - r + 4, 2, r - 2, c);
    fill_rect(cx, cy - 1, r - 4, 2, c);
}

static void icon_download(int cx, int cy, int s, u32 c)
{
    int w = s * 10 / 100;
    if (w < 2) w = 2;
    fill_rect(cx - w / 2, cy - s * 42 / 100, w, s * 40 / 100, c);
    fill_tri(cx - s * 24 / 100, cy + s * 2 / 100,
             cx + s * 24 / 100, cy + s * 2 / 100,
             cx, cy + s * 34 / 100, c);
    fill_round(cx - s * 30 / 100, cy + s * 38 / 100, s * 60 / 100, 3, 1, c);
}

static void icon_sliders(int cx, int cy, int s, u32 c)
{
    for (int k = 0; k < 3; k++) {
        int y = cy - s * 26 / 100 + k * s * 26 / 100;
        fill_rect(cx - s * 34 / 100, y - 1, s * 68 / 100, 2, c);
        int dot = cx - s * 34 / 100 + (k == 0 ? s * 18 / 100 : (k == 1 ? s * 44 / 100 : s * 10 / 100));
        fill_circle(dot, y, 4, c);
    }
}

static void icon_back(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    for (int i = 0; i < r; i++) {
        fill_rect(cx - r + i, cy - i - 1, 3, 2, c);
        fill_rect(cx - r + i, cy + i - 1, 3, 2, c);
    }
    fill_rect(cx - r + 2, cy - 1, s * 70 / 100, 2, c);
}

/* 右向箭头：列表行「进入」用 */
static void icon_next(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    for (int i = 0; i < r; i++) {
        fill_rect(cx + r - 3 - i, cy - i - 1, 3, 2, c);
        fill_rect(cx + r - 3 - i, cy + i - 1, 3, 2, c);
    }
    fill_rect(cx - r + 2, cy - 1, s * 70 / 100, 2, c);
}

/* ============================ 组件 ============================ */

/* 封面：渐变 + 圆角裁剪 + 时长 */
static void cover(int x, int y, int w, int h, int i, int r, u32 bg)
{
    v_gradient(x, y, w, h, V[i].c0, V[i].c1);
    /* 封面里放一枚半透明的播放标记，看起来像视频缩略图而不是色块 */
    int cx = x + w / 2, cy = y + h / 2;
    int rr = (h < w ? h : w) / 5;
    if (rr < 10) rr = 10;
    if (w >= 140) {   /* 小缩略图不画标记，免得和时长角标叠在一起 */
        fill_circle(cx, cy, rr, RGBA(0xFF, 0xFF, 0xFF, 0x1E));
        stroke_circle(cx, cy, rr, 2, RGBA(0xFF, 0xFF, 0xFF, 0x3C));
        int ps = rr * 9 / 10;
        int pw = ps * 3 / 4;
        for (int k = 0; k < pw; k++) {
            int t = pw - 1 - k;
            int hh = ps * t / (pw > 1 ? pw - 1 : 1);
            if (hh <= 0) continue;
            fill_rect(cx - pw / 2 + k + 1, cy - hh / 2, 1, hh, RGBA(0xFF, 0xFF, 0xFF, 0x8C));
        }
    }
    round_mask(x, y, w, h, r, bg);
    dur_badge(x, y, w, h, V[i].dur);
}

/* ---------------------------- 横屏 ---------------------------- */

static void land_sidebar(const UiState *st)
{
    fill_rect(0, 0, 96, SCR_H, RGBA(0x0E, 0x0E, 0x14, 0xFF));
    fill_rect(95, 0, 1, SCR_H, C_LINE);

    for (int i = 0; i < 5; i++) {
        int cy = 128 + i * 96;
        bool on = (i == st->nav);
        u32 col = on ? PINK : TX2;
        int cx = 48;
        if (on) {
            fill_round(0, cy - 34, 4, 68, 2, PINK);
            fill_round(8, cy - 40, 80, 80, 16, RGBA(0xFB, 0x72, 0x99, 0x14));
        }
        if (i == 0) icon_home(cx, cy - 10, 26, col);
        else if (i == 1) icon_grid(cx, cy - 10, 24, col);
        else if (i == 2) icon_dyn(cx, cy - 10, 24, col);
        else if (i == 3) icon_fav(cx, cy - 10, 23, col);
        else icon_me(cx, cy - 10, 24, col);
        text_center(cx, cy + 16, 15, col, NAV_TXT[i]);
    }
}

static void land_topbar(const UiState *st)
{
    fill_rect(96, 0, SCR_W - 96, 88, RGBA(0x12, 0x12, 0x1A, 0xFF));
    fill_rect(96, 87, SCR_W - 96, 1, C_LINE);

    fill_round(118, 24, 40, 40, 13, PINK);
    text_center(138, 30, 26, RGBA(0xFF, 0xFF, 0xFF, 0xFF), "B");
    txt(168, 31, 23, TX, "哔哩口袋");

    /* 搜索框 */
    fill_round(740, 24, 250, 40, 20, C_CARD2);
    icon_search(768, 44, 22, TX2);
    txt(790, 33, 15, TX2, "搜索视频 · UP主");

    /* 登录 / 头像 / 旋转 */
    if (st->logged) {
        fill_circle(1048, 44, 18, C_CARD2);
        icon_me(1048, 44, 22, TX2);
        txt(1074, 34, 14, TX2, "陈可儿");
    } else {
        pill(1002, 24, 88, 40, PINK, "登录", 17, RGBA(0xFF, 0xFF, 0xFF, 0xFF));
        fill_circle(1126, 44, 18, C_CARD2);
        icon_me(1126, 44, 22, TX2);
    }

    fill_circle(1206, 44, 19, C_CARD2);
    icon_rotate(1206, 44, 22, TX2);
}

static void land_grid(const UiState *st)
{
    for (int i = 0; i < NV; i++) {
        int r = i / 4, c = i % 4;
        int x = 112 + c * 292, y = 108 + r * 196;
        fill_round(x, y, 274, 190, 14, C_CARD);
        cover(x, y, 274, 112, i, 14, C_CARD);
        text_wrap(x + 12, y + 120, 16, TX, V[i].t, 250, 2, 19);
        txt(x + 12, y + 162, 12, TX2, V[i].up);
        char pl[32];
        snprintf(pl, sizeof(pl), "%s播放", PL[i]);
        text_right(x + 262, y + 162, 12, TX2, pl);
        if (i == st->sel) stroke_round(x - 3, y - 3, 280, 196, 16, 3, PINK);
    }
}

static void land_section(const UiState *st)
{
    fill_round(112, 108, 300, 584, 14, C_CARD);
    txt(136, 126, 18, TX, "分区");
    static const char *CNT[8] = { "12.4 万", "9.8 万", "7.2 万", "6.5 万",
                                  "4.1 万", "8.9 万", "11.2 万", "3.6 万" };
    for (int i = 0; i < 8; i++) {
        int y = 166 + i * 64;
        bool on = (i == st->cat);
        if (on) fill_round(126, y - 8, 272, 56, 10, RGBA(0xFB, 0x72, 0x99, 0x1A));
        fill_round(140, y + 12, 4, 18, 2, on ? PINK : RGBA(0x4A, 0x4A, 0x56, 0xFF));
        txt(158, y + 8, 18, on ? TX : TX2, CATS[i]);
        text_right(384, y + 11, 13, on ? RGBA(0xD8, 0xD8, 0xDE, 0xFF) : RGBA(0x6A, 0x6A, 0x76, 0xFF), CNT[i]);
        if (on) fill_rect(126, y - 8, 3, 56, PINK);
    }

    /* 右侧排行 */
    int x = 436, w = 832;
    txt(x, 108, 22, TX, "本周排行");
    txt(x + 110, 116, 14, TX2, "· 每天 12:00 更新");
    for (int k = 0; k < 7; k++) {
        int y = 148 + k * 78;
        fill_round(x, y, w, 70, 12, k % 2 ? C_CARD : RGBA(0x14, 0x14, 0x1B, 0xFF));
        int vi = (st->cat * 3 + k) % NV;
        char num[4];
        snprintf(num, sizeof(num), "%d", k + 1);
        text_center(x + 26, y + 24, 18, (k < 3) ? PINK : TX2, num);
        cover(x + 48, y + 9, 90, 52, vi, 8, C_CARD);
        text_clip(x + 152, y + 14, 16, TX, V[vi].t, 480);
        txt(x + 152, y + 40, 13, TX2, V[vi].up);
        char pl[32];
        snprintf(pl, sizeof(pl), "%s播放", PL[vi]);
        text_right(x + w - 18, y + 26, 13, TX2, pl);
        if (k == st->sel) stroke_round(x - 2, y - 2, w + 4, 74, 13, 2, PINK);
    }
}

static void land_dynamic(const UiState *st)
{
    txt(112, 106, 22, TX, "动态");
    txt(170, 114, 14, TX2, "· 关注的人");
    for (int i = 0; i < 6; i++) {
        int col = i % 2, row = i / 2;
        int x = 112 + col * 586, y = 146 + row * 190;
        int w = 568, h = 176;
        fill_round(x, y, w, h, 14, C_CARD);
        fill_circle(x + 38, y + 38, 19, C_CARD2);
        icon_me(x + 38, y + 38, 22, TX2);
        txt(x + 68, y + 18, 16, TX, DYNS[i].up);
        txt(x + 68, y + 42, 12, TX2, DYNS[i].when);
        text_clip(x + 20, y + 74, 15, RGBA(0xD8, 0xD8, 0xDE, 0xFF), DYNS[i].text, w - 40);
        fill_round(x + 20, y + h - 52, w - 40, 32, 8, RGBA(0xFF, 0xFF, 0xFF, 0x06));
        fill_round(x + 30, y + h - 42, 44, 12, 3, C_CARD2);
        txt(x + 86, y + h - 46, 12, TX2, "转发  ·  评论  ·  点赞");
        if (i == st->sel) stroke_round(x - 3, y - 3, w + 6, h + 6, 16, 2, PINK);
    }
}

static void land_fav(const UiState *st)
{
    txt(112, 106, 22, TX, "我的收藏");
    txt(212, 114, 14, TX2, "· 默认收藏夹 · 6 个视频");
    for (int i = 0; i < 6; i++) {
        int y = 148 + i * 92;
        int x = 112, w = 1056;
        int vi = FAV_IDX[i];
        fill_round(x, y, w, 84, 12, i % 2 ? C_CARD : RGBA(0x14, 0x14, 0x1B, 0xFF));
        cover(x + 10, y + 10, 114, 64, vi, 8, C_CARD);
        text_clip(x + 140, y + 16, 17, TX, V[vi].t, 560);
        txt(x + 140, y + 46, 13, TX2, V[vi].up);
        char pl[48];
        snprintf(pl, sizeof(pl), "%s播放", PL[vi]);
        text_right(x + w - 20, y + 32, 13, TX2, pl);
        if (i == st->sel) stroke_round(x - 2, y - 2, w + 4, 88, 13, 2, PINK);
    }
}

static void land_me(const UiState *st)
{
    fill_round(112, 108, 460, 300, 16, C_CARD);
    fill_circle(192, 196, 44, C_CARD2);
    icon_me(192, 196, 50, TX2);
    txt(252, 168, 24, TX, st->logged ? "陈可儿" : "未登录");
    txt(252, 204, 13, TX2, st->logged ? "UID 10750208 · LV6" : "登录后同步收藏、历史与进度");
    pill(252, 236, 128, 38, st->logged ? C_CARD2 : PINK,
         st->logged ? "已登录" : "登录 / 注册", 15, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    const char *st_name[4] = { "关注", "粉丝", "获赞", "播放" };
    const char *st_val[4]  = { "128", "3.4 万", "12.6 万", "86.2 万" };
    for (int i = 0; i < 4; i++) {
        int cx = 152 + i * 100;
        text_center(cx, 340, 20, TX, st_val[i]);
        text_center(cx, 366, 12, TX2, st_name[i]);
    }

    fill_round(112, 424, 460, 268, 16, C_CARD);
    const char *menu[4] = { "历史记录", "稍后再看", "离线缓存", "设置" };
    for (int i = 0; i < 4; i++) {
        int y = 444 + i * 60;
        fill_round(132, y + 8, 34, 34, 10, C_CARD2);
        int icx = 149, icy = y + 25;
        if (i == 0) icon_clock(icx, icy, 18, TX2);
        else if (i == 1) icon_fav(icx, icy, 16, TX2);
        else if (i == 2) icon_download(icx, icy, 18, TX2);
        else icon_sliders(icx, icy, 18, TX2);
        txt(186, y + 14, 17, TX, menu[i]);
        if (i < 3) fill_rect(186, y + 50, 366, 1, C_LINE);
    }

    /* 右侧：最近观看 */
    txt(600, 108, 22, TX, "继续观看");
    for (int i = 0; i < 4; i++) {
        int y = 148 + i * 124;
        int vi = (i * 5 + 2) % NV;
        fill_round(600, y, 568, 112, 12, C_CARD);
        cover(610, y + 10, 156, 92, vi, 8, C_CARD);
        text_clip(784, y + 22, 16, TX, V[vi].t, 340);
        txt(784, y + 52, 13, TX2, V[vi].up);
        double p = (i == 0) ? 0.62 : (i == 1 ? 0.28 : 0.85);
        fill_round(784, y + 82, 300, 4, 2, RGBA(0xFF, 0xFF, 0xFF, 0x2A));
        fill_round(784, y + 82, (int)(300 * p), 4, 2, PINK);
    }
}

/* ---------------------------- 竖屏 ---------------------------- */

static Rect port_rot(void) { return R(PW - 78, 12, 60, 68); }

/* 竖屏视频区高度：按片源比例算，最多占满整屏 */
static int port_vh(void)
{
    int vh = 405;
    if (g_pl.open && g_pl.vw > 0) vh = g_pl.vh * PW / g_pl.vw;
    if (vh <= 0) vh = 405;
    if (vh > PH) vh = PH;
    return vh;
}

static void port_topbar(const UiState *st)
{
    fill_rect(0, 0, PW, 92, RGBA(0x12, 0x12, 0x1A, 0xFF));
    fill_round(16, 26, 40, 40, 13, PINK);
    text_center(36, 32, 26, RGBA(0xFF, 0xFF, 0xFF, 0xFF), "B");
    txt(64, 33, 22, TX, "哔哩口袋");

    fill_circle(508, 46, 18, C_CARD2);
    icon_search(508, 46, 24, TX2);
    fill_circle(570, 46, 18, C_CARD2);
    if (st->logged) icon_me(570, 46, 22, TX2);
    else { txt(552, 38, 13, TX2, "登录"); }

    Rect rr = port_rot();
    fill_circle(rr.x + rr.w / 2, rr.y + 34, 24, C_CARD2);
    icon_rotate(rr.x + rr.w / 2, rr.y + 34, 24, TX);
    fill_rect(0, 91, PW, 1, C_LINE);
}

static void port_chips(const UiState *st)
{
    const char *tabs[5] = { "关注", "推荐", "热门", "影视", "直播" };
    for (int i = 0; i < 5; i++) {
        bool on = (i == 1);
        u32 col = on ? TX : RGBA(0xFF, 0xFF, 0xFF, 0x8A);
        text_center(72 + i * 144, 112, 21, col, tabs[i]);
        if (on) fill_round(72 + i * 144 - 14, 146, 28, 4, 2, PINK);
    }
    (void)st;
}

static void port_tabs(const UiState *st)
{
    fill_rect(0, PH - 126, PW, 126, RGBA(0x0B, 0x0B, 0x10, 0xF2));
    fill_rect(0, PH - 126, PW, 1, C_LINE);
    for (int i = 0; i < 5; i++) {
        int cx = 72 + i * 144;
        bool on = (i == st->nav);
        u32 col = on ? PINK : TX2;
        if (i == 0) icon_home(cx, PH - 82, 24, col);
        else if (i == 1) icon_grid(cx, PH - 82, 22, col);
        else if (i == 2) icon_dyn(cx, PH - 82, 22, col);
        else if (i == 3) icon_fav(cx, PH - 82, 21, col);
        else icon_me(cx, PH - 82, 22, col);
        text_center(cx, PH - 44, 13, col, NAV_TXT[i]);
    }
}

static void port_grid(const UiState *st)
{
    for (int i = 0; i < NV; i++) {
        int c = i % 2, r = i / 2;
        int x = 20 + c * 348, y = 168 + r * 244;
        if (y + 232 > PH - 130) break;
        fill_round(x, y, 332, 232, 14, C_CARD);
        cover(x, y, 332, 160, i, 14, C_CARD);
        text_wrap(x + 12, y + 168, 15, TX, V[i].t, 308, 2, 18);
        txt(x + 12, y + 206, 11, TX2, V[i].up);
        char pl[32];
        snprintf(pl, sizeof(pl), "%s播放", PL[i]);
        text_right(x + 320, y + 206, 11, TX2, pl);
        if (i == st->sel) stroke_round(x - 3, y - 3, 338, 234, 16, 3, PINK);
    }
}

static void port_section(const UiState *st)
{
    txt(24, 108, 20, TX, "分区");
    txt(76, 114, 12, TX2, "· 8 个版块");
    for (int i = 0; i < 8; i++) {
        int c = i % 2, r = i / 2;
        int x = 20 + c * 348, y = 168 + r * 106;
        bool on = (i == st->cat);
        fill_round(x, y, 332, 92, 14, on ? RGBA(0xFB, 0x72, 0x99, 0x22) : C_CARD);
        fill_round(x + 20, y + 26, 5, 40, 2, on ? PINK : RGBA(0x4A, 0x4A, 0x56, 0xFF));
        txt(x + 42, y + 22, 20, on ? TX : TX2, CATS[i]);
        txt(x + 42, y + 54, 12, TX2, "128 个视频 · 2.4 万关注");
        if (on) stroke_round(x - 2, y - 2, 336, 96, 15, 2, PINK);
    }
    txt(20, 620, 20, TX, "本周排行");
    for (int k = 0; k < 4; k++) {
        int y = 660 + k * 100;
        int vi = (st->cat * 3 + k) % NV;
        fill_round(20, y, 680, 88, 12, k % 2 ? C_CARD : RGBA(0x14, 0x14, 0x1B, 0xFF));
        char num[4]; snprintf(num, sizeof(num), "%d", k + 1);
        text_center(42, y + 30, 18, k < 3 ? PINK : TX2, num);
        cover(66, y + 12, 112, 64, vi, 8, C_CARD);
        text_clip(192, y + 16, 16, TX, V[vi].t, 480);
        txt(192, y + 46, 13, TX2, V[vi].up);
    }
}

static void port_dynamic(const UiState *st)
{
    txt(24, 108, 20, TX, "动态");
    txt(76, 114, 12, TX2, "· 关注的人");
    for (int i = 0; i < 4; i++) {
        int y = 168 + i * 210;
        fill_round(20, y, 680, 196, 14, C_CARD);
        fill_circle(56, y + 40, 20, C_CARD2);
        icon_me(56, y + 40, 22, TX2);
        txt(88, y + 20, 16, TX, DYNS[i].up);
        txt(88, y + 46, 12, TX2, DYNS[i].when);
        text_wrap(36, y + 78, 15, RGBA(0xD8, 0xD8, 0xDE, 0xFF), DYNS[i].text, 648, 2, 24);
        fill_round(36, y + 140, 648, 42, 10, RGBA(0xFF, 0xFF, 0xFF, 0x06));
        txt(52, y + 152, 13, TX2, "转发  ·  评论  ·  点赞");
        if (i == st->sel) stroke_round(18, y - 2, 684, 200, 15, 2, PINK);
    }
}

static void port_fav(const UiState *st)
{
    txt(24, 108, 20, TX, "我的收藏");
    txt(140, 114, 12, TX2, "默认收藏夹 · 6 个视频");
    for (int i = 0; i < 5; i++) {
        int y = 152 + i * 126;
        int vi = FAV_IDX[i];
        fill_round(20, y, 680, 116, 14, i % 2 ? C_CARD : RGBA(0x14, 0x14, 0x1B, 0xFF));
        cover(32, y + 11, 168, 94, vi, 8, C_CARD);
        text_clip(216, y + 18, 16, TX, V[vi].t, 460);
        txt(216, y + 50, 13, TX2, V[vi].up);
        char pl[48];
        snprintf(pl, sizeof(pl), "%s播放", PL[vi]);
        txt(216, y + 74, 12, TX2, pl);
        if (i == st->sel) stroke_round(18, y - 2, 684, 120, 15, 2, PINK);
    }
}

static void port_me(const UiState *st)
{
    txt(24, 108, 20, TX, "我的");
    fill_round(20, 148, 680, 268, 16, C_CARD);
    fill_circle(96, 246, 44, C_CARD2);
    icon_me(96, 246, 50, TX2);
    txt(160, 214, 24, TX, st->logged ? "陈可儿" : "未登录");
    txt(160, 250, 13, TX2, st->logged ? "UID 10750208 · LV6" : "登录后同步收藏、历史与进度");
    pill(160, 286, 132, 40, st->logged ? C_CARD2 : PINK,
         st->logged ? "已登录" : "登录 / 注册", 15, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    const char *st_name[4] = { "关注", "粉丝", "获赞", "播放" };
    const char *st_val[4]  = { "128", "3.4 万", "12.6 万", "86.2 万" };
    for (int i = 0; i < 4; i++) {
        int cx = 100 + i * 160;
        text_center(cx, 372, 20, TX, st_val[i]);
        text_center(cx, 398, 12, TX2, st_name[i]);
    }

    const char *menu[5] = { "历史记录", "稍后再看", "离线缓存", "设置", "关于" };
    for (int i = 0; i < 5; i++) {
        int y = 456 + i * 88;
        fill_round(20, y, 680, 76, 14, C_CARD);
        fill_round(40, y + 20, 36, 36, 11, C_CARD2);
        int icx = 58, icy = y + 38;
        if (i == 0) icon_clock(icx, icy, 19, TX2);
        else if (i == 1) icon_fav(icx, icy, 17, TX2);
        else if (i == 2) icon_download(icx, icy, 19, TX2);
        else if (i == 3) icon_sliders(icx, icy, 19, TX2);
        else icon_comment(icx, icy, 18, TX2);
        txt(94, y + 26, 18, TX, menu[i]);
        icon_next(672, y + 38, 16, TX2);
    }
}

/* ---------------------------- 播放页 ---------------------------- */

static Rect land_video_rect(void) { return R(112, 108, 800, 450); }

static void land_play(const UiState *st)
{
    Rect r = land_video_rect();
    fill_round(r.x, r.y, r.w, r.h, 10, C_BLACK);
    if (g_pl.open && player_has_frame()) {
        player_blit();
    } else if (g_pl.open) {
        fill_round(r.x, r.y, r.w, r.h, 10, RGBA(0x08, 0x08, 0x0C, 0xFF));
        fill_circle(r.x + r.w / 2, r.y + r.h / 2 - 18, 34, C_CARD2);
        icon_play(r.x + r.w / 2 + 2, r.y + r.h / 2 - 18, 26, RGBA(0xFF, 0xFF, 0xFF, 0x55));
        text_center(r.x + r.w / 2, r.y + r.h / 2 + 40, 19, TX, "正在加载…");
        text_center(r.x + r.w / 2, r.y + r.h / 2 + 68, 13, TX2, "在等第一帧，解码器已经在跑了");
    } else {
        cover(r.x, r.y, r.w, r.h, st->vid, 10, C_BLACK);
        fill_rect(r.x, r.y, r.w, r.h, RGBA(0, 0, 0, 0x78));
        {
            text_center(r.x + r.w / 2, r.y + r.h / 2 - 46, 24, TX, "这个视频没打开");
            if (g_pl_err[0])
                text_clip(r.x + 30, r.y + r.h / 2 - 6, 15, TX2, g_pl_err, r.w - 60);
            text_center(r.x + r.w / 2, r.y + r.h / 2 + 30, 15, PINK, "按 Y 看调试信息");
        }
    }

    if (g_pl.open && player_has_frame() && !g_pl.playing)
        fill_circle(r.x + r.w / 2, r.y + r.h / 2, 34, RGBA(0, 0, 0, 0x66));

    /* 右侧评论 */
    int cx = 936, cw = 320;
    fill_round(cx, 108, cw, 450, 12, C_CARD);
    txt(cx + 18, 124, 18, TX, "评论 1.2 万");
    const char *cmts[5] = {
        "这个风扇型号能给个链接吗",
        "改完待机温度多少，我 45 度",
        "铜箔那步建议加一层绝缘",
        "三小时不降频，比我这台强太多",
        "求个拆机工具清单，谢谢老哥",
    };
    for (int i = 0; i < 5; i++) {
        int y = 168 + i * 74;
        fill_circle(cx + 30, y + 14, 14, C_CARD2);
        text_clip(cx + 54, y + 2, 14, RGBA(0xD8, 0xD8, 0xDE, 0xFF), cmts[i], cw - 70);
        txt(cx + 54, y + 26, 12, TX2, "12 分钟前 · 点赞 246");
    }

    /* 标题与 UP */
    txt(112, 578, 22, TX, V[st->vid].t);
    txt(112, 612, 13, TX2, V[st->vid].meta);
    fill_circle(122, 664, 18, C_CARD2);
    icon_me(122, 664, 21, TX2);
    txt(150, 648, 16, TX, V[st->vid].up);
    txt(150, 670, 12, TX2, "42.8 万粉丝 · 182 个视频");
    pill(760, 646, 92, 36, PINK, "+ 关注", 15, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    /* 操作行 */
    const char *ops[4] = { "点赞", "投币", "收藏", "分享" };
    for (int i = 0; i < 4; i++) {
        int cx2 = 960 + i * 84;
        fill_circle(cx2, 664, 18, C_CARD2);
        if (i == 0) icon_heart(cx2, 664, 24, TX2);
        else if (i == 1) icon_coin(cx2, 664, 24, TX2);
        else if (i == 2) icon_fav(cx2, 664, 22, TX2);
        else icon_share(cx2, 664, 22, TX2);
        text_center(cx2, 690, 11, TX2, ops[i]);
    }
}

static void port_play(const UiState *st)
{
    int vh = port_vh();
    bool full = (vh > PH * 3 / 5);   /* 竖屏满屏片源：只留覆盖式控件 */

    if (g_pl.open && player_has_frame()) {
        fill_rect(0, 0, PW, vh, C_BLACK);
        player_blit();
    } else if (g_pl.open) {
        fill_rect(0, 0, PW, vh, RGBA(0x08, 0x08, 0x0C, 0xFF));
        fill_circle(PW / 2, vh / 2 - 16, 32, C_CARD2);
        icon_play(PW / 2 + 2, vh / 2 - 16, 24, RGBA(0xFF, 0xFF, 0xFF, 0x55));
        text_center(PW / 2, vh / 2 + 40, 19, TX, "正在加载…");
    } else {
        cover(0, 0, PW, vh, st->vid, 0, C_BLACK);
        fill_rect(0, 0, PW, vh, RGBA(0, 0, 0, 0x78));
        {
            text_center(PW / 2, vh / 2 - 60, 24, TX, "这个视频没打开");
            if (g_pl_err[0]) text_clip(34, vh / 2 - 20, 15, TX2, g_pl_err, PW - 68);
            text_center(PW / 2, vh / 2 + 20, 15, PINK, "按 Y 看调试信息");
        }
    }

    /* 顶部返回 + 标题 */
    fill_circle(44, 46, 22, RGBA(0, 0, 0, 0x70));
    icon_back(44, 46, 18, TX);
    text_clip(80, 34, 17, TX, V[st->vid].t, PW - 140);

    if (full) return;
    int iy = vh + 78;
    fill_circle(48, iy + 22, 18, C_CARD2);
    icon_me(48, iy + 22, 21, TX2);
    txt(78, iy + 8, 16, TX, V[st->vid].up);
    txt(78, iy + 32, 12, TX2, V[st->vid].meta);
    pill(PW - 120, iy + 6, 96, 34, PINK, "+ 关注", 14, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    txt(24, iy + 66, 14, RGBA(0xD8, 0xD8, 0xDE, 0xFF), "简介：这期把全过程拍下来了，工具清单放在置顶评论。");

    int oy = iy + 110;
    const char *ops[4] = { "点赞", "投币", "收藏", "分享" };
    for (int i = 0; i < 4; i++) {
        int cx2 = 96 + i * 176;
        fill_circle(cx2, oy, 22, C_CARD2);
        if (i == 0) icon_heart(cx2, oy, 26, TX2);
        else if (i == 1) icon_coin(cx2, oy, 26, TX2);
        else if (i == 2) icon_fav(cx2, oy, 24, TX2);
        else icon_share(cx2, oy, 24, TX2);
        text_center(cx2, oy + 28, 12, TX2, ops[i]);
    }

    /* 评论 + 相关推荐，把竖屏下方填满 */
    int cy2 = oy + 62;
    txt(24, cy2, 18, TX, "评论 1.2 万");
    const char *cmts[3] = {
        "这个风扇型号能给个链接吗",
        "改完待机温度多少，我 45 度",
        "求个拆机工具清单，谢谢老哥",
    };
    for (int i = 0; i < 3; i++) {
        int y = cy2 + 34 + i * 62;
        fill_circle(42, y + 12, 14, C_CARD2);
        text_clip(66, y, 14, RGBA(0xD8, 0xD8, 0xDE, 0xFF), cmts[i], PW - 90);
        txt(66, y + 22, 11, TX2, "12 分钟前 · 点赞 246");
    }

    int ry = cy2 + 34 + 3 * 62 + 18;
    txt(24, ry, 18, TX, "相关推荐");
    for (int i = 0; i < 3; i++) {
        int y = ry + 34 + i * 96;
        if (y + 88 > PH - 150) break;
        int vi = (st->vid + i + 1) % NV;
        cover(24, y, 132, 78, vi, 8, C_CARD);
        text_wrap(172, y + 6, 15, TX, V[vi].t, PW - 200, 2, 19);
        txt(172, y + 52, 11, TX2, V[vi].up);
    }
}

/* ---------------------------- 控制条 ---------------------------- */

void ui_bar(const UiState *st, UiBar *b)
{
    memset(b, 0, sizeof(*b));
    if (st->mode == MODE_LAND) {
        int y = land_video_rect().y + land_video_rect().h - 34;
        b->y = y;
        b->play_x = land_video_rect().x + 32;
        b->play_y = y;
        b->play_r = 20;
        b->px0 = land_video_rect().x + 164;   /* 让开左边的「00:00 / 00:00」 */
        b->px1 = land_video_rect().x + land_video_rect().w - 232;
        b->vol_x = land_video_rect().x + land_video_rect().w - 96;
        b->vbot = y - 34;
        b->vtop = y - 34 - 96;
        b->full_x = land_video_rect().x + land_video_rect().w - 42;
        b->full_y = y;
        (void)y;
    } else {
        int vh = port_vh();
        int y = (vh > PH * 3 / 5) ? PH - 106 : vh + 38;
        b->y = y;
        b->play_x = 46;
        b->play_y = y;
        b->play_r = 18;
        b->px0 = 176;
        b->px1 = PW - 88;
        b->vol_x = -1000;
        b->vbot = y; b->vtop = y;
        b->full_x = PW - 44;
        b->full_y = y;
    }
}

static void draw_bar(const UiState *st)
{
    UiBar b;
    ui_bar(st, &b);
    int y = b.y;

    /* 底部压暗，白字才看得清 */
    if (st->mode == MODE_LAND) {
        Rect v = land_video_rect();
        fill_rect(v.x, y - 54, v.w, v.h - (y - 54 - v.y), RGBA(0, 0, 0, 0x55));
    } else {
        fill_rect(0, y - 40, PW, 80, RGBA(0, 0, 0, 0x55));
    }

    /* 播放 / 暂停 */
    fill_circle(b.play_x, b.play_y, b.play_r, RGBA(0, 0, 0, 0x88));
    if (g_pl.playing) icon_pause(b.play_x, b.play_y, 18, TX);
    else icon_play(b.play_x + 1, b.play_y, 18, TX);

    /* 时间 */
    char t1[16], t2[16];
    int s1 = (int)(g_pl.pos < 0 ? 0 : g_pl.pos);
    int s2 = (int)(g_pl.dur < 0 ? 0 : g_pl.dur);
    snprintf(t1, sizeof(t1), "%02d:%02d", s1 / 60, s1 % 60);
    snprintf(t2, sizeof(t2), "%02d:%02d", s2 / 60, s2 % 60);
    int ts = st->mode == MODE_LAND ? 14 : 13;
    int ty = y - ts / 2 - 1;
    int tx = b.play_x + b.play_r + 12;
    txt(tx, ty, ts, TX, t1);
    int w1 = text_w(t1, ts);
    txt(tx + w1 + 5, ty, ts, RGBA(0xFF, 0xFF, 0xFF, 0x70), "/");
    txt(tx + w1 + 13, ty, ts, RGBA(0xFF, 0xFF, 0xFF, 0x70), t2);

    /* 进度 */
    fill_round(b.px0, y - 2, b.px1 - b.px0, 4, 2, RGBA(0xFF, 0xFF, 0xFF, 0x3A));
    double p = g_pl.dur > 0 ? g_pl.pos / g_pl.dur : 0;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    int fw = (int)((b.px1 - b.px0) * p);
    if (fw > 2) fill_round(b.px0, y - 2, fw, 4, 2, PINK);
    fill_circle(b.px0 + fw, y, 8, PINK);

    if (st->mode == MODE_LAND) {
        /* 倍速 */
        fill_round(b.px1 + 22, y - 15, 56, 30, 15, RGBA(0, 0, 0, 0x80));
        text_center(b.px1 + 50, y - 9, 14, TX, "1.0x");

        /* 音量 */
        fill_circle(b.vol_x, y, 18, RGBA(0, 0, 0, 0x80));
        icon_speaker(b.vol_x, y, 22, TX);
        fill_round(b.vol_x - 13, b.vbot - 96, 26, 96, 13, RGBA(0, 0, 0, 0xA0));
        fill_round(b.vol_x - 3, b.vbot - 86, 6, 76, 3, RGBA(0xFF, 0xFF, 0xFF, 0x33));
        int fh = (int)(76 * g_pl.volume);
        if (fh > 2) fill_round(b.vol_x - 3, b.vbot - 10 - fh, 6, fh, 3, PINK);
        fill_circle(b.vol_x, b.vbot - 10 - fh, 7, TX);

        /* 全屏 */
        fill_circle(b.full_x, y, 18, RGBA(0, 0, 0, 0x80));
        icon_full(b.full_x, y, 22, TX);
    } else {
        fill_circle(b.full_x, y, 18, RGBA(0, 0, 0, 0x80));
        icon_full(b.full_x, y, 22, TX);
    }
}

/* ---------------------------- 调试 ---------------------------- */

static void draw_debug(const UiState *st)
{
    int w = st->mode == MODE_LAND ? 800 : PW - 40;
    int h = 300, x = 20;
    int y = st->mode == MODE_LAND ? 20 : 168;
    fill_round(x, y, w, h, 12, RGBA(0, 0, 0, 0xE0));
    stroke_round(x, y, w, h, 12, 2, PINK);

    char l[7][240];
    snprintf(l[0], sizeof(l[0]), "page %d  mode %s  font %s",
             (int)st->page, st->mode == MODE_PORT ? "PORT" : "LAND", font_status());
    snprintf(l[1], sizeof(l[1]), "open %d  playing %d  frames %d  has_frame %d",
             g_pl.open, g_pl.playing, player_frames(), player_has_frame() ? 1 : 0);
    snprintf(l[2], sizeof(l[2]), "video %dx%d  dur %.1f  pos %.2f",
             g_pl.vw, g_pl.vh, g_pl.dur, g_pl.pos);
    snprintf(l[3], sizeof(l[3]), "audio %s  vol %.2f", player_audio_status(), g_pl.volume);
    snprintf(l[4], sizeof(l[4]), "path %s", g_pl.path[0] ? g_pl.path : "-");
    snprintf(l[5], sizeof(l[5]), "err  %s", g_pl_err[0] ? g_pl_err : "-");
    snprintf(l[6], sizeof(l[6]), "touch raw %d,%d n=%d", st->touch_x, st->touch_y, st->touch_n);
    for (int i = 0; i < 7; i++)
        text_clip(x + 16, y + 14 + i * 38, 16, (i == 5 && g_pl_err[0]) ? PINK : TX, l[i], w - 32);
}

/* ============================ 命中 ============================ */

static int rect_hit(int rx, int ry, int rw, int rh, int x, int y)
{
    return x >= rx && y >= ry && x < rx + rw && y < ry + rh;
}

void ui_map_touch(const UiState *st, int sx, int sy, int *cx, int *cy)
{
    if (st->mode == MODE_PORT) {
        /* 画布 720×1280 顺时针旋转后铺满 1280×720 */
        *cx = sy;
        *cy = (PH - 1) - sx;
    } else {
        *cx = sx;
        *cy = sy;
    }
}

UiHit ui_hit(const UiState *st, int x, int y)
{
    UiHit h = { HIT_NONE, 0 };

    if (st->mode == MODE_LAND) {
        /* 侧栏 */
        for (int i = 0; i < 5; i++) {
            if (rect_hit(0, 128 + i * 96 - 44, 96, 88, x, y)) { h.kind = HIT_NAV; h.idx = i; return h; }
        }
        if (y < 88 && x > 96) {
            if (rect_hit(1186, 24, 42, 42, x, y)) { h.kind = HIT_ROTATE; return h; }
            if (rect_hit(730, 20, 270, 48, x, y)) { h.kind = HIT_SEARCH; return h; }
            if (!st->logged && rect_hit(994, 18, 104, 52, x, y)) { h.kind = HIT_LOGIN; return h; }
            if (rect_hit(1104, 22, 46, 46, x, y)) { h.kind = HIT_AVATAR; return h; }
            if (st->logged && rect_hit(1074, 22, 300, 44, x, y)) { h.kind = HIT_LOGIN; return h; }
            return h;
        }
    } else {
        /* 顶栏 */
        if (y < 92) {
            Rect rr = port_rot();
            if (rect_hit(rr.x, rr.y, rr.w, rr.h, x, y)) { h.kind = HIT_ROTATE; return h; }
            if (rect_hit(480, 20, 60, 60, x, y)) { h.kind = HIT_SEARCH; return h; }
            if (rect_hit(540, 20, 62, 60, x, y)) { h.kind = HIT_LOGIN; return h; }
            return h;
        }
        /* 底部标签 */
        if (y >= PH - 126) {
            int i = x / 144;
            if (i < 0) i = 0;
            if (i > 4) i = 4;
            h.kind = HIT_NAV; h.idx = i; return h;
        }
    }

    /* 播放页 */
    if (st->page == PG_PLAY) {
        if (st->mode == MODE_PORT) {
            if (rect_hit(20, 24, 52, 52, x, y)) { h.kind = HIT_BACK; return h; }
        }
        if (st->show_ctl) {
            UiBar b;
            ui_bar(st, &b);
            if (rect_hit(b.play_x - b.play_r - 6, b.play_y - b.play_r - 6,
                         b.play_r * 2 + 12, b.play_r * 2 + 12, x, y)) { h.kind = HIT_PLAYPAUSE; return h; }
            if (rect_hit(b.px0 - 14, b.y - 18, b.px1 - b.px0 + 28, 36, x, y)) { h.kind = HIT_SEEK; return h; }
            if (st->mode == MODE_LAND && rect_hit(b.vol_x - 16, b.vtop - 8, 32, b.vbot - b.vtop + 16, x, y)) {
                h.kind = HIT_VOL; return h;
            }
            if (rect_hit(b.full_x - 22, b.full_y - 22, 44, 44, x, y)) { h.kind = HIT_FULL; return h; }
        }
        if (st->mode == MODE_LAND && rect_hit(112, 108, 800, 450, x, y)) { h.kind = HIT_ITEM; h.idx = -1; return h; }
        return h;
    }

    /* 各一级页 */
    if (st->mode == MODE_LAND) {
        if (st->page == PG_RECO) {
            for (int i = 0; i < NV; i++) {
                int r = i / 4, c = i % 4;
                if (rect_hit(112 + c * 292, 108 + r * 196, 274, 190, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
            }
        } else if (st->page == PG_SECT) {
            for (int i = 0; i < 8; i++)
                if (rect_hit(126, 166 + i * 64 - 8, 272, 56, x, y)) { h.kind = HIT_CAT; h.idx = i; return h; }
            for (int k = 0; k < 7; k++)
                if (rect_hit(436, 148 + k * 78, 832, 70, x, y)) { h.kind = HIT_ITEM; h.idx = k; return h; }
        } else if (st->page == PG_DYN) {
            for (int i = 0; i < 6; i++) {
                int col = i % 2, row = i / 2;
                if (rect_hit(112 + col * 586, 146 + row * 190, 568, 176, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
            }
        } else if (st->page == PG_FAV) {
            for (int i = 0; i < 6; i++)
                if (rect_hit(112, 148 + i * 92, 1056, 84, x, y)) { h.kind = HIT_ITEM; h.idx = FAV_IDX[i]; return h; }
        } else if (st->page == PG_ME) {
            if (rect_hit(252, 236, 128, 38, x, y) || rect_hit(112, 108, 460, 300, x, y)) {
                h.kind = HIT_LOGIN; return h;
            }
            for (int i = 0; i < 4; i++)
                if (rect_hit(112, 424 + i * 60, 460, 60, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
            for (int i = 0; i < 4; i++)
                if (rect_hit(600, 148 + i * 124, 568, 112, x, y)) { h.kind = HIT_ITEM; h.idx = (i * 5 + 2) % NV; return h; }
        }
    } else {
        if (st->page == PG_RECO) {
            for (int i = 0; i < NV; i++) {
                int c = i % 2, r = i / 2;
                int yy = 168 + r * 244;
                if (yy + 232 > PH - 130) break;
                if (rect_hit(20 + c * 348, yy, 332, 232, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
            }
        } else if (st->page == PG_SECT) {
            for (int i = 0; i < 8; i++) {
                int c = i % 2, r = i / 2;
                if (rect_hit(20 + c * 348, 168 + r * 106, 332, 92, x, y)) { h.kind = HIT_CAT; h.idx = i; return h; }
            }
            for (int k = 0; k < 4; k++)
                if (rect_hit(20, 660 + k * 100, 680, 88, x, y)) { h.kind = HIT_ITEM; h.idx = (st->cat * 3 + k) % NV; return h; }
        } else if (st->page == PG_DYN) {
            for (int i = 0; i < 4; i++)
                if (rect_hit(20, 168 + i * 210, 680, 196, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
        } else if (st->page == PG_FAV) {
            for (int i = 0; i < 5; i++)
                if (rect_hit(20, 152 + i * 126, 680, 116, x, y)) { h.kind = HIT_ITEM; h.idx = FAV_IDX[i]; return h; }
        } else if (st->page == PG_ME) {
            if (rect_hit(160, 286, 132, 40, x, y) || rect_hit(20, 148, 680, 268, x, y)) { h.kind = HIT_LOGIN; return h; }
            for (int i = 0; i < 5; i++)
                if (rect_hit(20, 456 + i * 88, 680, 76, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
        }
    }
    return h;
}

/* ============================ 总入口 ============================ */

void ui_draw(const UiState *st)
{
    /* 每帧按当前模式重建画布：漏掉这一步会导致 g_cv 为 0×0 / 空指针，
       画面全黑，竖屏旋转时直接空指针崩溃。 */
    Canvas cv;
    if (st->mode == MODE_LAND) cv_begin(&cv, SCR_W, SCR_H);
    else                       cv_begin(&cv, PW, PH);

    if (st->mode == MODE_LAND) {
        cv_clear(C_BG);
        land_sidebar(st);
        land_topbar(st);
        if (st->page == PG_PLAY) {
            land_play(st);
            if (st->show_ctl) draw_bar(st);
        } else if (st->page == PG_RECO) land_grid(st);
        else if (st->page == PG_SECT)  land_section(st);
        else if (st->page == PG_DYN)   land_dynamic(st);
        else if (st->page == PG_FAV)   land_fav(st);
        else                           land_me(st);
    } else {
        cv_clear(C_BLACK);
        if (st->page == PG_PLAY) {
            port_play(st);
            if (st->show_ctl) draw_bar(st);
        } else {
            fill_rect(0, 0, PW, PH, C_BG);
            if (st->page == PG_RECO)      port_grid(st);
            else if (st->page == PG_SECT) port_section(st);
            else if (st->page == PG_DYN)  port_dynamic(st);
            else if (st->page == PG_FAV)  port_fav(st);
            else                          port_me(st);
            port_topbar(st);
            if (st->page == PG_RECO) port_chips(st);
            port_tabs(st);
        }
    }
    if (st->debug) draw_debug(st);
}
