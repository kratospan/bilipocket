/* ui.c —— 全部页面的绘制与命中的唯一来源（不含任何 libnx 服务调用）
 *
 * 几何尺寸全部对齐网页版 demo/index.html：
 *   竖屏 720×1280：顶栏 100 / 底部标签 96 / 内容留白 29
 *   横屏 1280×720：顶栏 88 / 侧栏 88 / 内容区 112,112,1144,540 / 卡片 268×151 gap 18
 */
#include "ui.h"
#include "gfx.h"
#include "player.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

extern char g_load_msg[96];   /* main.c：联网取流的进度文案 */

/* ============================ 内容 ============================ */

#define NV 12

typedef struct { const char *t, *up, *meta, *dur, *pl; u32 c0, c1; } Vid;

static const Vid V[NV] = {
    { "《G T A : 上 海》", "册那队长", "128.4 万播放 · 1.2 万弹幕 · 昨天 21:30", "02:00", "128.4 万",
      RGBA(0x3A, 0x1F, 0x4A, 0xFF), RGBA(0x14, 0x0A, 0x18, 0xFF) },
    { "#手工制作绘本 我的第四本《狼笑了》", "XS王棕棕", "9.9 万播放 · 862 弹幕 · 3 天前", "07:05", "9.9 万",
      RGBA(0x10, 0x2A, 0x2E, 0xFF), RGBA(0x06, 0x14, 0x18, 0xFF) },
    { "当山东话说唱遇到山东炒鸡——《勾芡的炒鸡》", "小思孩子啊", "18.2 万播放 · 1100 弹幕 · 5 天前", "01:52", "18.2 万",
      RGBA(0x2C, 0x14, 0x22, 0xFF), RGBA(0x16, 0x08, 0x12, 0xFF) },
    { "告诉两个豆包对面是假豆包，看谁能最先拆穿对方", "王高兴A", "64.7 万播放 · 5600 弹幕 · 昨天", "03:04", "64.7 万",
      RGBA(0x1A, 0x22, 0x3C, 0xFF), RGBA(0x08, 0x0E, 0x1E, 0xFF) },
    { "男人减速带之深度清洁解压专场", "机械瑞克", "31.5 万播放 · 2300 弹幕 · 2 天前", "03:47", "31.5 万",
      RGBA(0x2E, 0x24, 0x12, 0xFF), RGBA(0x18, 0x12, 0x06, 0xFF) },
    { "【难绷世界】2：专心“架狙”的骷髅", "恒憬", "93.1 万播放 · 8400 弹幕 · 4 天前", "01:35", "93.1 万",
      RGBA(0x14, 0x2A, 0x1E, 0xFF), RGBA(0x06, 0x16, 0x10, 0xFF) },
    { "【本家投稿】幽灵列车 / 初音ミク・重音テト", "TRAP_CHICK", "27.8 万播放 · 1900 弹幕 · 昨天", "02:34", "27.8 万",
      RGBA(0x26, 0x18, 0x30, 0xFF), RGBA(0x14, 0x0A, 0x1A, 0xFF) },
    { "我去了趟琉球，怎么到处都是汉字啊？？", "有山先生", "12.6 万播放 · 903 弹幕 · 6 天前", "31:52", "12.6 万",
      RGBA(0x10, 0x20, 0x30, 0xFF), RGBA(0x06, 0x10, 0x18, 0xFF) },
    { "【独家】牧神记 第112集 陷阱", "哔哩哔哩国创", "43.2 万播放 · 3100 弹幕 · 3 天前", "21:37", "43.2 万",
      RGBA(0x30, 0x1A, 0x1A, 0xFF), RGBA(0x1A, 0x0C, 0x0C, 0xFF) },
    { "【独家】《灵笼:落子无悔》前瞻PV", "灵笼", "8.4 万播放 · 512 弹幕 · 1 周前", "17:29", "8.4 万",
      RGBA(0x18, 0x1A, 0x2C, 0xFF), RGBA(0x0A, 0x0C, 0x18, 0xFF) },
    { "“当你背起母亲那一刻，就已经是你的成人礼了”", "比比老师", "22.9 万播放 · 1400 弹幕 · 2 天前", "11:43", "22.9 万",
      RGBA(0x22, 0x1C, 0x10, 0xFF), RGBA(0x12, 0x0E, 0x06, 0xFF) },
    { "带着2026年的AI穿越回2008，它能帮我抓到凶手吗", "富贵平安yyy", "15.3 万播放 · 1100 弹幕 · 5 天前", "19:49", "15.3 万",
      RGBA(0x1C, 0x24, 0x18, 0xFF), RGBA(0x0E, 0x12, 0x0A, 0xFF) },
};

/* 每条 UI 卡片背后的真实 BV 号，播放时按它去取流 */
const char *const V_BVID[NV] = {
    "BV1VwkYzuEnY", "BV1GmkWz1EAQ", "BV1nkCwzeE8W", "BV1YF1QzPEQv",
    "BV1CkknzpE4t", "BV1Nrkaz9ETQ", "BV1gukYzeEaa", "BV1ezkhzKECA",
    "BV1B3kazVEEx", "BV11k1CzaEBZ", "BV1NjkkzDE62", "BV1hMkWzVEXW",
};

static const char *NAV_TXT[5] = { "推荐", "分区", "动态", "收藏", "我的" };

/* 分区：网页版竖屏是 12 个版块 */
static const char *CATS[12] = { "动画", "番剧", "国创", "综艺", "电影", "电视剧",
                                "纪录片", "游戏", "鬼畜", "音乐", "舞蹈", "科技" };
static const char *CATS_SUB[12] = { "今日更新 128", "今日更新 46", "今日更新 21", "今日更新 34",
                                    "上新 12 部", "今日更新 58", "上新 8 部", "今日更新 302",
                                    "今日更新 88", "今日更新 176", "今日更新 142", "今日更新 264" };
static const u32 CATS_COL[12] = {
    RGBA(0xFB, 0x72, 0x99, 0xFF), RGBA(0xF2, 0x8C, 0x4B, 0xFF), RGBA(0x8C, 0x7C, 0xF2, 0xFF),
    RGBA(0xE8, 0x5C, 0x9A, 0xFF), RGBA(0x4B, 0x8C, 0xF2, 0xFF), RGBA(0x4B, 0xB8, 0xC8, 0xFF),
    RGBA(0x6C, 0xA8, 0x54, 0xFF), RGBA(0x54, 0xA8, 0xE8, 0xFF), RGBA(0xE0, 0xC0, 0x3C, 0xFF),
    RGBA(0xE8, 0x6C, 0x6C, 0xFF), RGBA(0xB0, 0x6C, 0xE0, 0xFF), RGBA(0x4C, 0xC8, 0xA0, 0xFF),
};

typedef struct { const char *up, *when, *text; int vid; } Dyn;
static void vid_stats(int x, int cy, int vid, int idx, int sz, u32 c);
static const char *DY_LIKE[6] = { "1.2万", "8462", "3321", "1.8万", "924", "2654" };
static const char *DY_CMT[6]  = { "328", "1204", "276", "3912", "158", "642" };

static const Dyn DYNS[6] = {
    { "硬核老张", "12 分钟前 · 投稿了视频", "散热改完跑了 3 小时《塞尔达》，最高 52 度，没降频。完整过程这周剪出来。", 0 },
    { "手柄研究所", "1 小时前 · 发布了动态", "今天的摇杆全拆了，漂移跟使用时长关系没想象中大，倒是灰尘影响最明显。", 4 },
    { "掌机日记", "3 小时前 · 转发了专栏", "两千块的机器跑 3A，帧数就那样，但真的能玩，冬季通勤有救了。", 5 },
    { "手工小满", "昨天 21:40 · 投稿了视频", "桌面摆件做完啦，剩下的边角料还够做一个小底座，要不要再开一版。", 7 },
    { "修机铺", "昨天 18:02 · 发布了动态", "老掌机救回来了，换屏换电池加清灰，一共花了不到一百。", 9 },
    { "通勤党", "2 天前 · 投稿了视频", "把市面上能买到的收纳包都塞进同一个背包试了一遍，结论在视频里。", 8 },
};

static const int FAV_IDX[6] = { 0, 3, 5, 7, 9, 10 };

static const char *CM_UP[5] = { "风扇工坊", "阿伟拆机", "散热小王", "机箱老中医", "焊锡味" };
static const char *CMTS[5] = {
    "这个风扇型号能给个链接吗",
    "改完待机温度多少，我 45 度",
    "铜箔那步建议加一层绝缘",
    "三小时不降频，比我这台强太多",
    "求个拆机工具清单，谢谢老哥",
};

/* ============================ 调色 / 小工具 ============================ */

#define PINK   C_PINK
#define TX     C_TX
#define TX2    C_TX2
#define TX3    RGBA(0x6B, 0x70, 0x76, 0xFF)
#define GLASS  RGBA(0x0A, 0x0B, 0x0E, 0xD6)
#define SIDEBG RGBA(0xFF, 0xFF, 0xFF, 0x0B)

static void txt(int x, int y, int s, u32 c, const char *t) { text(x, y, s, c, t); }

/* 竖直居中：s 为字号，cy 为文字视觉中心 */
static int vy(int cy, int s) { (void)s; return cy - text_mid(s); }

/* 所有带串的辅助都改成「按这串字真实墨迹」竖直居中，不再依赖字号常数 */
static void tv(int x, int cy, int s, u32 c, const char *t) { text(x, cy - text_ink_mid(t, s), s, c, t); }
static void tvc(int cx, int cy, int s, u32 c, const char *t) { text(cx - text_ink_cx(t, s), cy - text_ink_mid(t, s), s, c, t); }

/* 粗体：同一串画两遍，右移 1px（系统字体无粗体字重）；居中时按「宽+1」把两遍当整体对齐 */
static void tb(int x, int y, int s, u32 c, const char *t) { text(x, y, s, c, t); text(x + 1, y, s, c, t); }
static void tbv(int x, int cy, int s, u32 c, const char *t) { tb(x, cy - text_ink_mid(t, s), s, c, t); }
static void tbc(int cx, int cy, int s, u32 c, const char *t)
{
    int y = cy - text_ink_mid(t, s);
    int x0 = cx - text_ink_cx(t, s) - 1;   /* 粗体右移 1px 的半像素补偿 */
    text(x0, y, s, c, t);
    text(x0 + 1, y, s, c, t);
}

static void pill(int x, int y, int w, int h, u32 c, const char *label, int size, u32 tc)
{
    fill_round(x, y, w, h, h / 2, c);
    tvc(x + w / 2, y + h / 2, size, tc, label);
}

/* 竖直线性渐变（带 alpha，自己 blend；gfx 的 v_gradient 只画不透明） */
static void grad_v(int x, int y, int w, int h, u32 c, int a_top, int a_bot)
{
    if (h <= 0) return;
    for (int i = 0; i < h; i++) {
        int a = a_top + (a_bot - a_top) * i / (h > 1 ? h - 1 : 1);
        if (a <= 0) continue;
        fill_rect_a(x, y + i, w, 1, c, a);
    }
}

/* 三段式蒙版：上暗 → 中透 → 下暗（视频封面压字用） */
static void shade(int x, int y, int w, int h, int a1, int a3)
{
    int h1 = h * 20 / 100, h3 = h * 52 / 100, h2 = h - h1 - h3;
    grad_v(x, y, w, h1, 0x000000, a1, 0);
    (void)h2;
    grad_v(x, y + h - h3, w, h3, 0x000000, 0, a3);
}

/* 左上/右上角时长角标（卡片满幅封面时用，避免压住标题） */
static void dur_badge_top(int x, int y, int w, const char *dur, int size)
{
    int ins = size >= 14 ? 10 : 14;
    int tw = text_w(dur, size) + 12;
    fill_round(x + w - tw - ins, y + ins, tw, size + 7, 5, RGBA(0, 0, 0, 0xAA));
    text(x + w - tw - ins + 6, y + ins + 3, size, TX, dur);
}

/* 径向柔光：按距离做平方衰减，避免出现一圈圈的硬边 */
static void glow(int cx, int cy, int r, u32 c, int a_max)
{
    if (r <= 0 || a_max <= 0) return;
    int x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
    for (int y = y0; y <= y1; y += 2) {
        for (int x = x0; x <= x1; x += 1) {
            double dx = x - cx, dy = y - cy;
            double d2 = dx * dx + dy * dy;
            if (d2 > (double)r * r) continue;
            double k = 1.0 - sqrt(d2) / r;
            int a = (int)(a_max * k * k);
            if (a > 0) fill_rect_a(x, y, 1, 2, c, a);
        }
    }
}

/* 右下角时长角标 */
static void dur_badge(int x, int y, int w, int h, const char *dur, int size)
{
    int tw = text_w(dur, size) + 12;
    fill_round(x + w - tw - 8, y + h - size - 12, tw, size + 7, 5, RGBA(0, 0, 0, 0xAA));
    text(x + w - tw - 2, y + h - size - 9, size, TX, dur);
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
    fill_round(x0, y0, w, w, 3, c);
    fill_round(x0 + w + gap, y0, w, w, 3, c);
    fill_round(x0, y0 + w + gap, w, w, 3, c);
    fill_round(x0 + w + gap, y0 + w + gap, w, w, 3, c);
}

static void icon_dyn(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    stroke_circle(cx, cy, r, 2, c);
    int bw = s * 28 / 100, bh = s * 46 / 100;
    int bx = cx - s * 12 / 100;
    for (int i = 0; i < bw; i++) {
        int t = bw - 1 - i;
        int hh = bh * t / (bw > 1 ? bw - 1 : 1);
        if (hh <= 0) continue;
        fill_rect(bx + i, cy - hh / 2, 1, hh, c);
    }
}

static void icon_fav(int cx, int cy, int s, u32 c)
{
    int w = s * 72 / 100, h = s;
    if (w < 8) w = 8;
    int x0 = cx - w / 2, top = cy - h / 2, bot = cy + h / 2;
    int notch = h * 32 / 100, half = w / 2;
    for (int i = 0; i < w; i++) {
        int ad = i - half; if (ad < 0) ad = -ad;
        int edge = bot - (notch * (half - ad)) / (half > 0 ? half : 1);
        if (edge >= top) fill_rect(x0 + i, top, 1, edge - top + 1, c);
    }
}

static void icon_me(int cx, int cy, int s, u32 c)
{
    fill_circle(cx, cy - s * 18 / 100, s * 19 / 100, c);
    int r = s * 32 / 100, cyy = cy + s * 10 / 100;
    for (int dy = 0; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r) dx++;
        fill_rect(cx - dx, cyy + dy, dx * 2 + 1, 1, c);
    }
}

static void icon_search(int cx, int cy, int s, u32 c)
{
    int r = s * 40 / 100;
    stroke_circle(cx - s * 6 / 100, cy - s * 6 / 100, r, 2, c);
    for (int i = 0; i < s * 28 / 100; i++)
        fill_circle(cx + r * 7 / 10 + i, cy + r * 7 / 10 + i, 1, c);
}

static void icon_rotate(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= r * r && d2 >= (r - 3) * (r - 3)) {
                if (dy < 0 && dx > 0) continue;
                put_px(cx + dx, cy + dy, c);
            }
        }
    fill_tri(cx + r - 2, cy - r - 3, cx + r + 5, cy - r + 1, cx + r - 3, cy - r + 6, c);
}

static void icon_play(int cx, int cy, int s, u32 c)
{
    /* demo PLAY_SVG: M9 6.3v11.4l9.4-5.7L9 6.3z（24 单位）
       w/h=9.4/11.4，墨迹中心 x=13.7（相对盒心 12 右偏 1.7 = 0.181w），这就是视觉居中 */
    int h = s, w = (s * 825 + 500) / 1000;
    cx += (int)((float)w * 0.181f + 0.5f);
    int base = cx - w / 2;
    for (int i = 0; i < w; i++) {
        int t = w - 1 - i;
        int hh = h * t / (w > 1 ? w - 1 : 1);
        if (hh <= 0) continue;
        fill_rect(base + i, cy - hh / 2, 1, hh, c);
    }
}

static void icon_pause(int cx, int cy, int s, u32 c)
{
    int w = s * 14 / 100;
    fill_round(cx - s / 3, cy - s / 2, w, s, 1, c);
    fill_round(cx + s / 3 - w, cy - s / 2, w, s, 1, c);
}

/* 一段圆弧（度），用折线近似，给声波用 */
static void wave_arc(float cx, float cy, float r, float a0, float a1, float sw, u32 c)
{
    float p[24]; int n = 0;
    int steps = 12;
    for (int i = 0; i <= steps; i++) {
        float a = (a0 + (a1 - a0) * i / steps) * 3.14159265f / 180.0f;
        p[n++] = cx + r * cosf(a);
        p[n++] = cy + r * sinf(a);
    }
    path_stroke(0, 0, 1.0f, sw, c, p, steps + 1, 0);
}

static void speaker_body(int cx, int cy, int s, u32 c)
{
    fill_rect(cx - s * 30 / 100, cy - s * 14 / 100, s * 14 / 100 + 1, s * 28 / 100, c);
    fill_tri(cx - s * 16 / 100, cy - s * 14 / 100,
             cx - s * 16 / 100, cy + s * 14 / 100,
             cx + s * 6 / 100, cy + s * 32 / 100, c);
    fill_tri(cx - s * 16 / 100, cy - s * 14 / 100,
             cx + s * 6 / 100, cy - s * 32 / 100,
             cx + s * 6 / 100, cy + s * 32 / 100, c);
}

/* 有声：喇叭 + 三道弧形声波 */
static void icon_speaker(int cx, int cy, int s, u32 c)
{
    speaker_body(cx, cy, s, c);
    float ox = cx + s * 0.06f, oy = cy;
    float sw = s * 0.085f;
    wave_arc(ox, oy, s * 0.30f, -52.0f, 52.0f, sw, c);
    wave_arc(ox, oy, s * 0.52f, -52.0f, 52.0f, sw, c);
}

/* 静音：和有声完全一样的喇叭+三道弧，再被一道斜杠整体划过 */
static void icon_mute(int cx, int cy, int s, u32 c)
{
    speaker_body(cx, cy, s, c);
    float ox = cx + s * 0.06f, oy = cy;
    float sw = s * 0.085f;
    wave_arc(ox, oy, s * 0.30f, -52.0f, 52.0f, sw, c);
    wave_arc(ox, oy, s * 0.52f, -52.0f, 52.0f, sw, c);
    /* 斜杠：斜穿喇叭与声波，比图标略短一圈 */
    float p[4] = { (float)(cx - s * 0.30f), (float)(cy + s * 0.34f),
                   (float)(cx + s * 0.34f), (float)(cy - s * 0.34f) };
    path_stroke(0, 0, 1.0f, s * 0.10f, c, p, 2, 0);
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

/* demo 的 HEART_SVG / CMT_SVG 原样展平成折线（24 单位坐标） */
static const float HEART_PTS[] = { 12.00f,20.40f,11.84f,20.30f,11.39f,20.00f,10.72f,19.53f,9.87f,18.89f,8.92f,18.10f,7.90f,17.18f,6.88f,16.13f,5.93f,14.98f,5.08f,13.73f,4.41f,12.41f,3.96f,11.03f,3.80f,9.60f,3.93f,8.68f,4.24f,7.80f,4.72f,7.00f,5.35f,6.31f,6.11f,5.77f,6.96f,5.39f,7.87f,5.19f,8.80f,5.18f,9.72f,5.35f,10.58f,5.71f,11.35f,6.23f,12.00f,6.90f,12.65f,6.23f,13.42f,5.71f,14.28f,5.35f,15.20f,5.18f,16.13f,5.19f,17.04f,5.39f,17.89f,5.77f,18.65f,6.31f,19.28f,7.00f,19.76f,7.80f,20.07f,8.68f,20.20f,9.60f,20.04f,11.03f,19.59f,12.41f,18.92f,13.73f,18.07f,14.98f,17.12f,16.13f,16.10f,17.18f,15.08f,18.10f,14.13f,18.89f,13.28f,19.53f,12.61f,20.00f,12.16f,20.30f,12.00f,20.40f };
#define HEART_N 49

static const float CMT_PTS[] = { 20.40f,12.20f,20.32f,13.18f,20.10f,14.12f,19.73f,15.01f,19.24f,15.84f,18.64f,16.61f,17.92f,17.30f,17.12f,17.91f,16.22f,18.42f,15.25f,18.84f,14.22f,19.14f,13.13f,19.33f,12.00f,19.40f,11.75f,19.40f,11.50f,19.39f,11.25f,19.37f,11.00f,19.35f,10.76f,19.32f,10.51f,19.29f,10.27f,19.25f,10.03f,19.21f,9.79f,19.16f,9.56f,19.10f,9.33f,19.04f,9.10f,18.98f,4.60f,20.20f,5.90f,16.80f,5.58f,16.50f,5.28f,16.18f,5.00f,15.84f,4.74f,15.48f,4.51f,15.11f,4.30f,14.73f,4.11f,14.33f,3.96f,13.92f,3.83f,13.50f,3.72f,13.07f,3.65f,12.64f,3.60f,12.20f,3.68f,11.22f,3.90f,10.28f,4.27f,9.39f,4.76f,8.56f,5.36f,7.79f,6.08f,7.10f,6.88f,6.49f,7.78f,5.98f,8.75f,5.56f,9.78f,5.26f,10.87f,5.07f,12.00f,5.00f,13.72f,6.12f,15.19f,6.99f,16.43f,7.67f,17.47f,8.20f,18.31f,8.62f,18.97f,8.97f,19.49f,9.31f,19.87f,9.67f,20.13f,10.09f,20.29f,10.62f,20.38f,11.31f,20.40f,12.20f };
#define CMT_N 63

static void glyph_stroke(int cx, int cy, int s, float sw24,
                         float ink_cx, float ink_cy, u32 c, const float *p, int n)
{
    float sc = (float)s / 24.0f;
    int ox = (int)((float)cx - ink_cx * sc + 0.5f);
    int oy = (int)((float)cy - ink_cy * sc + 0.5f);
    path_stroke(ox, oy, sc, sw24 * sc, c, p, n, 1);
}

static void icon_heart(int cx, int cy, int s, u32 c)
{
    glyph_stroke(cx, cy, s, 2.0f, 12.0f, 12.789f, c, HEART_PTS, HEART_N);
}

static void icon_coin(int cx, int cy, int s, u32 c)
{
    stroke_circle(cx, cy, s / 2, 2, c);
    fill_round(cx - 2, cy - s * 22 / 100, 4, s * 44 / 100, 2, c);
}

static void icon_comment(int cx, int cy, int s, u32 c)
{
    glyph_stroke(cx, cy, s, 1.9f, 12.0f, 12.6f, c, CMT_PTS, CMT_N);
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

static void icon_next(int cx, int cy, int s, u32 c)
{
    int r = s / 2;
    for (int i = 0; i < r; i++) {
        fill_rect(cx + r - 3 - i, cy - i - 1, 3, 2, c);
        fill_rect(cx + r - 3 - i, cy + i - 1, 3, 2, c);
    }
    fill_rect(cx - r + 2, cy - 1, s * 70 / 100, 2, c);
}

/* ============================ 封面 ============================ */

/* 渐变封面 + 可选播放标记；r 为圆角，bg 是圆角外的底色 */
static void cover(int x, int y, int w, int h, int i, int r, u32 bg, bool mark)
{
    if (i < 0) i = 0;
    if (i >= NV) i = NV - 1;
    v_gradient(x, y, w, h, V[i].c0, V[i].c1);
    /* 大图才加柔光，模拟照片的明暗层次，避免整块死黑（小卡省性能） */
    if (w >= 300) {
        glow(x + w * 3 / 10, y + h * 3 / 10, w / 3, RGBA(0xFF, 0xFF, 0xFF, 0xFF), 30);
        glow(x + w * 8 / 10, y + h * 7 / 10, w / 4, RGBA(0xFB, 0x72, 0x99, 0xFF), 26);
    }
    if (mark) {
        int cx = x + w / 2, cy = y + h / 2;
        int rr = (h < w ? h : w) / 6;
        if (rr < 8) rr = 8;
        if (rr > 34) rr = 34;
        fill_circle(cx, cy, rr, RGBA(0xFF, 0xFF, 0xFF, 0x1C));
        stroke_circle(cx, cy, rr, 2, RGBA(0xFF, 0xFF, 0xFF, 0x3A));
        icon_play(cx + 1, cy, rr * 9 / 10, RGBA(0xFF, 0xFF, 0xFF, 0x8C));
    }
    if (r > 0) round_mask(x, y, w, h, r, bg);
}

static const char *PORT_TTL[8] = { "推荐", "分区", "动态", "收藏", "我的", "播放", "设置", "关于本机" };
static int port_ttl_idx(const UiState *st);
static void ic_sun(float ox, float oy, float sc, u32 c);
static void ic_rot(float ox, float oy, float sc, u32 c);
static void ic_search(float ox, float oy, float sc, u32 c);

/* ============================ 横屏 ============================ */

#define L_TOP   88
#define L_SIDE  88
#define L_MX    112
#define L_MY    112
#define L_MW    1144
#define L_CW    268
#define L_CH    151
#define L_GAP   18

static Rect land_card_rect(int i)
{
    int c = i % 4, r = i / 4;
    return R(L_MX + 6 + c * (L_CW + L_GAP), L_MY + 6 + r * (L_CH + L_GAP), L_CW, L_CH);
}

static void land_topbar(const UiState *st)
{
    fill_rect(0, 0, SCR_W, L_TOP, GLASS);
    fill_rect(0, L_TOP - 1, SCR_W, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));

    /* 左上角与竖屏一致：只写当前页名，不再写死品牌名 */
    tbv(26, 44, 26, TX, PORT_TTL[port_ttl_idx(st)]);

    /* 右：旋转 / 主题 / 用户 / 登录 / 搜索，尺寸与竖屏顶栏同源（58 圆钮、34 字号图标） */
    int by = (L_TOP - 58) / 2;
    int rx = SCR_W - 22;
    rx -= 58; fill_circle(rx + 29, by + 29, 29, C_CARD);
    ic_rot(rx + 12, by + 12, 34.0f / 24.0f, TX2);   rx -= 13;
    rx -= 58; fill_circle(rx + 29, by + 29, 29, C_CARD);
    ic_sun(rx + 14, by + 14, 30.0f / 24.0f, TX2);   rx -= 13;
    rx -= 58; fill_circle(rx + 29, by + 29, 29, C_CARD);
    if (st->logged) icon_me(rx + 29, by + 29, 26, TX2);
    else ic_search(rx + 14, by + 14, 30.0f / 24.0f, TX3);   /* 未登录时占位用搜索图形 */
    rx -= 13;

    if (!st->logged) {
        int lw = text_w("登录", 22) + 44;
        if (lw < 88) lw = 88;
        fill_round(rx - lw, by, lw, 58, 29, PINK);
        tbc(rx - lw / 2, by + 29, 22, RGBA(0xFF, 0xFF, 0xFF, 0xFF), "登录");
        rx -= lw + 13;
    }

    fill_round(rx - 250, 20, 250, 48, 16, C_CARD);
    stroke_round(rx - 250, 20, 250, 48, 16, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    icon_search(rx - 224, 44, 20, TX2);
    tv(rx - 200, 44, 15, TX3, "搜索视频 · UP主");
}

static void land_sidebar(const UiState *st)
{
    fill_rect(0, L_TOP, L_SIDE, SCR_H - L_TOP, SIDEBG);
    fill_rect(L_SIDE - 1, L_TOP, 1, SCR_H - L_TOP, RGBA(0xFF, 0xFF, 0xFF, 0x12));

    int n = 5, h = SCR_H - L_TOP, step = h / n;
    for (int i = 0; i < n; i++) {
        int cy = L_TOP + step * i + step / 2;
        bool on = (i == st->nav);
        u32 col = on ? PINK : TX2;
        if (on) fill_round(0, cy - 16, 3, 32, 2, PINK);
        if (i == 0) icon_home(L_SIDE / 2, cy - 10, 26, col);
        else if (i == 1) icon_grid(L_SIDE / 2, cy - 10, 24, col);
        else if (i == 2) icon_dyn(L_SIDE / 2, cy - 10, 24, col);
        else if (i == 3) icon_fav(L_SIDE / 2, cy - 10, 22, col);
        else icon_me(L_SIDE / 2, cy - 10, 24, col);
        if (on) tbc(L_SIDE / 2, cy + 18, 12, col, NAV_TXT[i]);
        else    tvc(L_SIDE / 2, cy + 18, 12, col, NAV_TXT[i]);
    }
}

/* 横屏卡片：整块封面 + 底部压字，跟网页版 .lcard 一致 */
/* 单行标题：超宽就截断加省略号（不再用两行排版占位） */
static void text_ell(int x, int cy, int size, u32 c, const char *s, int maxw)
{
    if (text_w(s, size) <= maxw) { tv(x, cy, size, c, s); return; }
    const char *ell = "\xE2\x80\xA6";
    int ew = text_w(ell, size);
    char buf[512];
    int n = 0, acc = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int len = (*p < 0x80) ? 1 : ((*p >> 5) == 6 ? 2 : ((*p >> 4) == 14 ? 3 : 4));
        char tmp[5];
        memcpy(tmp, p, len); tmp[len] = 0;
        int w = text_w(tmp, size);
        if (acc + w + ew > maxw || n + len >= (int)sizeof(buf) - 5) break;
        memcpy(buf + n, p, len); n += len; acc += w; p += len;
    }
    memcpy(buf + n, ell, 4); n += 3; buf[n] = 0;
    tv(x, cy, size, c, buf);
}

static void land_card(int i, bool focus)
{
    Rect r = land_card_rect(i);
    cover(r.x, r.y, r.w, r.h, i, 20, C_BG, false);
    shade(r.x, r.y, r.w, r.h, 0, 0xB8);
    dur_badge_top(r.x, r.y, r.w, V[i].dur, 11);
    round_mask(r.x, r.y, r.w, r.h, 20, C_BG);   /* 徽章画完再裁一次圆角，角上不会留方块 */
    text_ell(r.x + 12, r.y + r.h - 18, 14, TX, V[i].t, r.w - 24);
    if (focus) {
        stroke_round(r.x - 1, r.y - 1, r.w + 2, r.h + 2, 21, 3, PINK);
        stroke_round(r.x - 4, r.y - 4, r.w + 8, r.h + 8, 24, 1, RGBA(0xFF, 0xFF, 0xFF, 0xAA));
    }
}

static void land_grid(const UiState *st)
{
    for (int i = 0; i < NV; i++) land_card(i, i == st->sel);
}


/* ---- 分区图标：逐个照 demo 的 SVG 几何（24×24 视图框，描边 2）---- */
static void c_poly(float ox, float oy, float sc, float sw, u32 c, const float *p, int n, int closed)
{
    path_stroke((int)(ox + 0.5f), (int)(oy + 0.5f), sc, sw, c, p, n, closed);
}
static void c_box(float ox, float oy, float sc, float sw, u32 c, float x, float y, float w, float h, float r)
{
    stroke_round((int)(ox + x * sc + 0.5f), (int)(oy + y * sc + 0.5f),
                 (int)(w * sc + 0.5f), (int)(h * sc + 0.5f), (int)(r * sc + 0.5f), (int)(sw + 0.5f), c);
}
static void c_cir(float ox, float oy, float sc, float sw, u32 c, float x, float y, float r)
{
    stroke_circle((int)(ox + x * sc + 0.5f), (int)(oy + y * sc + 0.5f), (int)(r * sc + 0.5f), (int)(sw + 0.5f), c);
}
static void c_arc(float ox, float oy, float sc, float sw, u32 c, float x, float y, float r, float a0, float a1)
{
    float pts[20]; int n = 0;
    for (int k = 0; k <= 8; k++) {
        double a = a0 + (a1 - a0) * k / 8.0;
        pts[n * 2] = x + (float)cos(a) * r;
        pts[n * 2 + 1] = y + (float)sin(a) * r;
        n++;
    }
    c_poly(ox, oy, sc, sw, c, pts, n, 0);
}
static void cat_icon(int i, float ox, float oy, float sc, u32 c)
{
    float sw = 2.0f * sc;
    const float PI_ = 3.14159265f;
    switch (i) {
    case 0: case 4: {                       /* 动画 / 电影：电视 + 提手 */
        c_box(ox, oy, sc, sw, c, 3, 6, 18, 12, 2);
        const float p1[] = { 8, 6, 8, 4, 16, 4, 16, 6 };
        c_poly(ox, oy, sc, sw, c, p1, 4, 0);
        break; }
    case 1: {                               /* 番剧：电视 + 播放三角 */
        c_box(ox, oy, sc, sw, c, 3, 5, 18, 14, 2);
        const float p1[] = { 10, 9, 15, 12, 10, 15 };
        c_poly(ox, oy, sc, sw, c, p1, 3, 1);
        break; }
    case 2: {                               /* 国创：宫殿 */
        const float p1[] = { 4, 20, 4, 8, 12, 4, 20, 8, 20, 20 };
        c_poly(ox, oy, sc, sw, c, p1, 5, 0);
        const float p2[] = { 9, 20, 9, 14, 15, 14, 15, 20 };
        c_poly(ox, oy, sc, sw, c, p2, 4, 0);
        break; }
    case 3: {                               /* 综艺：四角星 */
        const float p1[] = { 12, 3, 14.5f, 9.5f, 21, 12, 14.5f, 14.5f, 12, 21, 9.5f, 14.5f, 3, 12, 9.5f, 9.5f };
        c_poly(ox, oy, sc, sw, c, p1, 8, 1);
        break; }
    case 5: {                               /* 电视剧：屏幕 + 底座 */
        c_box(ox, oy, sc, sw, c, 3, 5, 18, 13, 2);
        const float p1[] = { 8, 21, 16, 21 };
        c_poly(ox, oy, sc, sw, c, p1, 2, 0);
        break; }
    case 6: {                               /* 纪录片：赤道 + 地球 */
        c_cir(ox, oy, sc, sw, c, 12, 12, 9);
        const float p1[] = { 3, 12, 21, 12 };
        c_poly(ox, oy, sc, sw, c, p1, 2, 0);
        break; }
    case 7: {                               /* 游戏：手柄 + 十字 */
        c_box(ox, oy, sc, sw, c, 2.5f, 8, 19, 9, 4.5f);
        const float p1[] = { 7.5f, 10.5f, 7.5f, 14.5f };
        c_poly(ox, oy, sc, sw, c, p1, 2, 0);
        const float p2[] = { 5.5f, 12.5f, 9.5f, 12.5f };
        c_poly(ox, oy, sc, sw, c, p2, 2, 0);
        break; }
    case 8:                                 /* 鬼畜：小半圆 */
        c_arc(ox, oy, sc, sw, c, 11, 15, 7, PI_, 2 * PI_);
        break;
    case 9: {                               /* 音乐：双音符 */
        const float p1[] = { 9, 18, 9, 5, 19, 3, 19, 16 };
        c_poly(ox, oy, sc, sw, c, p1, 4, 0);
        c_cir(ox, oy, sc, sw, c, 6.5f, 18, 2.5f);
        c_cir(ox, oy, sc, sw, c, 16.5f, 16, 2.5f);
        break; }
    case 10: {                              /* 舞蹈：人形 */
        c_cir(ox, oy, sc, sw, c, 12, 6, 2.5f);
        const float p1[] = { 12, 9, 9.5f, 10.5f, 7.5f, 13.5f, 8.5f, 20 };
        c_poly(ox, oy, sc, sw, c, p1, 4, 0);
        const float p2[] = { 12, 9, 14.5f, 10.5f, 16.5f, 13.5f, 15.5f, 20 };
        c_poly(ox, oy, sc, sw, c, p2, 4, 0);
        break; }
    default: {                              /* 科技：芯片 */
        c_box(ox, oy, sc, sw, c, 4, 4, 16, 16, 3);
        c_box(ox, oy, sc, sw, c, 9, 9, 6, 6, 0);
        break; }
    }
}

static void land_section(const UiState *st)
{
    for (int i = 0; i < 12; i++) {
        int c = i % 4, r = i / 4;
        int x = L_MX + c * 292, y = L_MY + r * 186, w = 268, h = 168;
        fill_round(x, y, w, h, 18, C_CARD);
        stroke_round(x, y, w, h, 18, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
        fill_circle(x + w - 54, y + 54, 46, (CATS_COL[i] & 0x00FFFFFF) | 0x14);

        fill_round(x + 18, y + h / 2 - 32, 64, 64, 18, (CATS_COL[i] & 0x00FFFFFF) | 0x40000000);
        cat_icon(i, x + 18 + (64 - 40) / 2.0f, y + h / 2 - 20.0f, 40.0f / 24.0f, CATS_COL[i]);
        tbv(x + 84, y + h / 2 - 14, 19, TX, CATS[i]);
        tv(x + 84, y + h / 2 + 16, 12, TX3, CATS_SUB[i]);

        if (i == st->sel) {
            stroke_round(x, y, w, h, 18, 2, PINK);
            stroke_round(x - 3, y - 3, w + 6, h + 6, 21, 1, RGBA(0xFB, 0x72, 0x99, 0x55));
        }
    }
}

/* 横屏动态：单列竖向列表，文字在上、视频块在下；整列在右区水平居中 */
static const int LD_W = 686, LD_H = 260, LD_GAP = 18;   /* 右区宽度的 60%，卡片随内容略压低 */
static int ld_x(void) { return L_MX + (L_MW - LD_W) / 2; }

static void land_dynamic(const UiState *st)
{
    const int w = LD_W, h = LD_H, gap = LD_GAP;
    int x = ld_x();
    for (int i = 0; i < 6; i++) {
        int y = L_MY + i * (h + gap);
        if (y + h > SCR_H - 12) break;          /* 只放完整卡片，露出切口会很难看 */
        fill_round(x, y, w, h, 20, C_CARD);
        stroke_round(x, y, w, h, 20, 1, RGBA(0xFF, 0xFF, 0xFF, 0x12));

        fill_circle(x + 44, y + 44, 24, C_CARD2);
        icon_me(x + 44, y + 44, 28, TX2);
        tbv(x + 82, y + 38, 16, TX, DYNS[i].up);
        text_right(x + w - 20, y + 30, 13, TX3, DYNS[i].when);

        text_wrap(x + 20, y + 78, 15, RGBA(0xE4, 0xE4, 0xEA, 0xFF), DYNS[i].text,
                  w - 40, 2, 24);

        /* 视频块：小封面在左竖向居中，右侧标题最多三行（不足三行不省略），统计贴块底 */
        int bx = x + 20, by = y + 131, bw = w - 40, bh = 114;
        const int cvw = 112, cvh = 63;
        int cyv = by + (bh - cvh) / 2;
        fill_round(bx, by, bw, bh, 16, C_CARD2);
        cover(bx + 8, cyv, cvw, cvh, DYNS[i].vid, 8, C_CARD2, false);
        dur_badge(bx + 8, cyv, cvw, cvh, V[DYNS[i].vid].dur, 9);
        int tx = bx + 8 + cvw + 18, tw2 = bw - (8 + cvw + 18) - 12;
        text_wrap(tx, by + 8, 17, TX, V[DYNS[i].vid].t, tw2, 3, 24);
        vid_stats(tx, by + bh - 18, DYNS[i].vid, i, 15, TX3);

        if (i == st->sel) stroke_round(x - 3, y - 3, w + 6, h + 6, 23, 2, PINK);
    }
}

static void land_fav(const UiState *st)
{
    const char *tabs[4] = { "默认收藏夹", "纪录片", "游戏实况", "音乐现场" };
    int cx = L_MX;
    for (int i = 0; i < 4; i++) {
        bool on = (i == 0);
        int sz = on ? 17 : 15;
        int tw = text_w(tabs[i], sz);
        if (on) tbv(cx, L_MY + 16, sz, TX, tabs[i]);
        else    tv(cx, L_MY + 16, sz, TX2, tabs[i]);
        if (on) fill_round(cx, L_MY + 36, tw, 3, 2, PINK);
        cx += tw + 26;
    }
    text_right(L_MX + L_MW, L_MY + 10, 12, TX3, "按收藏时间");

    for (int k = 0; k < 6; k++) {
        int c = k % 4, r = k / 4;
        int x = L_MX + 6 + c * (L_CW + L_GAP), y = L_MY + 56 + r * (L_CH + L_GAP);
        int i = FAV_IDX[k];
        cover(x, y, L_CW, L_CH, i, 16, C_BG, false);
        shade(x, y, L_CW, L_CH, 0, 0xB8);
        dur_badge_top(x, y, L_CW, V[i].dur, 11);
        text_wrap(x + 10, y + L_CH - 46, 13, TX, V[i].t, L_CW - 20, 2, 17);
        if (k == st->sel) {
            stroke_round(x - 1, y - 1, L_CW + 2, L_CH + 2, 17, 3, PINK);
            stroke_round(x - 4, y - 4, L_CW + 8, L_CH + 8, 20, 1, RGBA(0xFF, 0xFF, 0xFF, 0xAA));
        }
    }
}

static void land_me(const UiState *st)
{
    int x = L_MX, y = L_MY, w = L_MW;
    fill_round(x, y, w, 188, 26, C_CARD);
    stroke_round(x, y, w, 188, 26, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    /* 头像 116（中心 y+94），文字列从头像右侧留 28 起，三行整体在卡内垂直居中 */
    fill_circle(x + 32 + 43, y + 94, 43, C_CARD2);
    stroke_circle(x + 32 + 43, y + 94, 43, 2, RGBA(0xFB, 0x72, 0x99, 0x66));
    icon_me(x + 32 + 43, y + 94, 46, TX3);

    int tx = x + 32 + 86 + 28;
    int ty0 = y + 46;                                  /* 25+8+12+16+36 = 97，居中后顶边 */
    tbv(tx, ty0 + 13, 25, TX, st->logged ? "陈可儿" : "未登录");
    tv(tx, ty0 + 46, 12, TX3, st->logged ? "UID 10750208 · LV6" : "登录后同步收藏、历史与关注");
    if (st->logged) {
        pill(tx, ty0 + 62, 58, 26, RGBA(0xFB, 0x72, 0x99, 0x2E), "LV6", 13, PINK);
        pill(tx + 68, ty0 + 62, 76, 26, RGBA(0xFF, 0xFF, 0xFF, 0x12), "大会员", 13, TX);
    } else {
        pill(tx, ty0 + 61, 136, 36, PINK, "登录 / 注册", 15, RGBA(0xFF, 0xFF, 0xFF, 0xFF));
    }

    const char *sn[3] = { "关注", "粉丝", "获赞" };
    const char *sv[3] = { "128", "2.4万", "18.6万" };
    for (int i = 0; i < 3; i++) {
        int cx = x + w - 440 + i * 112;
        tbc(cx, y + 82, 23, TX, sv[i]);
        tvc(cx, y + 112, 12, TX3, sn[i]);
    }

    int by = y + 206, bh = 334;
    fill_round(x, by, 372, bh, 22, C_CARD);
    stroke_round(x, by, 372, bh, 22, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    tbv(x + 20, by + 30, 18, TX, "我的收藏");
    tv(x + 108, by + 30, 12, TX3, "128 个视频 · 3 个收藏夹");
    for (int i = 0; i < 3; i++) {
        int ry = by + 58 + i * 62;
        int vi = FAV_IDX[i];
        fill_round(x + 16, ry, 340, 54, 14, C_CARD2);
        cover(x + 24, ry + 7, 76, 40, vi, 8, C_CARD2, false);
        text_ell(x + 110, ry + 14, 13, TX, V[vi].t, 180);
        char s[48]; snprintf(s, sizeof(s), "%s播放", V[vi].pl);
        tv(x + 110, ry + 40, 11, TX3, s);
    }
    tv(x + 20, by + bh - 24, 12, TX3, "登录后查看全部收藏夹");
    tv(x + 296, by + bh - 24, 12, PINK, "进入 ›");

    const char *mn[4] = { "历史记录", "稍后再看", "我的投稿", "设置" };
    const char *ms[4] = { "今天看过 12 条", "37 个视频", "6 个视频", "外观 · 播放 · 系统" };
    for (int i = 0; i < 4; i++) {
        int c = i % 2, r = i / 2;
        int mx = x + 390 + c * 386, my = by + r * 176;
        fill_round(mx, my, 368, 158, 20, C_CARD);
        stroke_round(mx, my, 368, 158, 20, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
        fill_round(mx + 22, my + 58, 42, 42, 14, C_CARD2);
        int icx = mx + 43, icy = my + 79;
        if (i == 0) icon_clock(icx, icy, 20, TX2);
        else if (i == 1) icon_fav(icx, icy, 18, TX2);
        else if (i == 2) icon_download(icx, icy, 20, TX2);
        else icon_sliders(icx, icy, 20, TX2);
        tbv(mx + 80, my + 64, 15, TX, mn[i]);
        tv(mx + 80, my + 92, 11, TX3, ms[i]);
        icon_next(mx + 340, my + 79, 16, TX3);
    }
}

static Rect land_video_rect(void) { return R(L_MX, L_MY, 800, 450); }

/* ---- 缓冲动画：一段 330° 的弧，每帧转一点 ---- */
static float s_spin = 0.0f;

static void spin_draw(int cx, int cy, float sc)
{
    enum { N = 24 };
    float rr = 22.0f * sc, sw = 3.8f * sc;
    float p[(N + 1) * 2];
    for (int i = 0; i <= N; i++) {
        float a = (s_spin + 320.0f * (float)i / (float)N) * 3.14159265f / 180.0f;
        p[i * 2]     = (float)cx + cosf(a) * rr;
        p[i * 2 + 1] = (float)cy + sinf(a) * rr;
    }
    /* 头亮尾淡：分三段近似渐隐 */
    path_stroke(0, 0, 1.0f, sw, RGBA(0xFF, 0xFF, 0xFF, 0xF2), p, 15, false);
    path_stroke(0, 0, 1.0f, sw, RGBA(0xFF, 0xFF, 0xFF, 0xA0), p + 28, 5, false);
    path_stroke(0, 0, 1.0f, sw, RGBA(0xFF, 0xFF, 0xFF, 0x4A), p + 36, 5, false);
    /* 圆头收尾，避免折线端点发方 */
    fill_circle((int)p[0], (int)p[1], sw * 0.5f, RGBA(0xFF, 0xFF, 0xFF, 0xF2));
}

/* 已有画面但数据没跟上：压暗一层 + 转圈，不打断播放 */
static void buf_overlay(int x, int y, int w, int h)
{
    fill_rect(x, y, w, h, RGBA(0x00, 0x00, 0x00, 0x66));
    spin_draw(x + w / 2, y + h / 2 - 12, 1.0f);
    tbc(x + w / 2, y + h / 2 + 28, 15, TX, "缓冲中…");
}

static void draw_bar(const UiState *st);

/* ---- 横屏全屏：只有视频 + 控件条 ---- */
static void land_play_full(const UiState *st)
{
    fill_rect(0, 0, SCR_W, SCR_H, C_BLACK);
    if (g_pl.open && player_has_frame()) {
        player_blit();
        if (player_buffering()) buf_overlay(0, 0, SCR_W, SCR_H);
    } else if (g_pl.open) {
        fill_rect(0, 0, SCR_W, SCR_H, RGBA(0x08, 0x08, 0x0C, 0xFF));
        spin_draw(SCR_W / 2, SCR_H / 2 - 16, 1.0f);
        tvc(SCR_W / 2, SCR_H / 2 + 34, 17, TX,
            player_buffering() ? "缓冲中…" : "正在加载…");
    } else {
        cover(0, 0, SCR_W, SCR_H, st->vid, 0, C_BLACK, false);
        fill_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 0x55));
        if (g_pl_err[0]) {
            tbc(SCR_W / 2, SCR_H / 2 - 16, 22, TX, "这个视频没打开");
            text_clip(80, SCR_H / 2 + 20, 14, TX2, g_pl_err, SCR_W - 160);
        } else {
            tbc(SCR_W / 2, SCR_H / 2 - 10, 22, TX,
                g_load_msg[0] ? g_load_msg : "正在加载…");
        }
    }
    if (g_pl.open && player_has_frame() && !g_pl.playing)
        fill_circle(SCR_W / 2, SCR_H / 2, 34, RGBA(0, 0, 0, 0x66));
    if (st->show_ctl) draw_bar(st);
}

static void land_play(const UiState *st)
{
    Rect r = land_video_rect();
    fill_round(r.x, r.y, r.w, r.h, 12, C_BLACK);
    if (g_pl.open && player_has_frame()) {
        player_blit();
        if (player_buffering()) buf_overlay(r.x, r.y, r.w, r.h);
    } else if (g_pl.open) {
        fill_rect(r.x, r.y, r.w, r.h, RGBA(0x08, 0x08, 0x0C, 0xFF));
        spin_draw(r.x + r.w / 2, r.y + r.h / 2 - 16, 1.0f);
        tvc(r.x + r.w / 2, r.y + r.h / 2 + 34, 17, TX,
            player_buffering() ? "缓冲中…" : "正在加载…");
    } else {
        cover(r.x, r.y, r.w, r.h, st->vid, 12, C_BLACK, true);
        fill_rect(r.x, r.y, r.w, r.h, RGBA(0, 0, 0, 0x66));
        if (g_pl_err[0]) {
            tbc(r.x + r.w / 2, r.y + r.h / 2 - 24, 22, TX, "这个视频没打开");
            text_clip(r.x + 30, r.y + r.h / 2 + 4, 14, TX2, g_pl_err, r.w - 60);
            tbc(r.x + r.w / 2, r.y + r.h / 2 + 40, 14, PINK, "按 Y 看调试信息");
        } else {
            fill_circle(r.x + r.w / 2, r.y + r.h / 2 - 16, 32, C_CARD2);
            icon_play(r.x + r.w / 2 + 2, r.y + r.h / 2 - 16, 24, RGBA(0xFF, 0xFF, 0xFF, 0x55));
            tbc(r.x + r.w / 2, r.y + r.h / 2 + 36, 19, TX,
                g_load_msg[0] ? g_load_msg : "正在加载…");
        }
    }
    if (g_pl.open && player_has_frame() && !g_pl.playing)
        fill_circle(r.x + r.w / 2, r.y + r.h / 2, 34, RGBA(0, 0, 0, 0x66));

    int cx = L_MX + r.w + 18, cw = SCR_W - cx - 24;

    /* ---- 右栏上半：推荐视频 ---- */
    fill_round(cx, L_MY, cw, 226, 16, C_CARD);
    stroke_round(cx, L_MY, cw, 226, 16, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    tbv(cx + 16, L_MY + 26, 15, TX, "推荐视频");
    for (int i = 0; i < 3; i++) {
        int y = L_MY + 44 + i * 60;
        int vi = (st->vid + i + 1) % NV;
        fill_round(cx + 12, y, 84, 48, 12, C_CARD2);
        cover(cx + 12, y, 84, 48, vi, 12, C_CARD2, false);
        text_wrap(cx + 104, y + 1, 13, TX, V[vi].t, cw - 118, 2, 17);
        char ss[64];
        snprintf(ss, sizeof(ss), "%s 播放", V[vi].pl);
        tv(cx + 104, y + 40, 11, TX3, ss);
    }

    /* ---- 右栏下半：评论 ---- */
    int cy2 = L_MY + 238, chh = 212;
    fill_round(cx, cy2, cw, chh, 16, C_CARD);
    stroke_round(cx, cy2, cw, chh, 16, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    tbv(cx + 16, cy2 + 26, 15, TX, "评论 1.2 万");
    for (int i = 0; i < 2; i++) {
        int y = cy2 + 46 + i * 72;
        fill_circle(cx + 30, y + 14, 13, C_CARD2);
        icon_me(cx + 30, y + 14, 16, TX3);
        text_clip(cx + 52, y, 13, RGBA(0xD8, 0xD8, 0xDE, 0xFF), CMTS[i], cw - 70);
        tv(cx + 52, y + 32, 11, TX3, "12 分钟前 · 点赞 246");
    }

    int ty = L_MY + r.h + 16;
    text_clip(L_MX, ty, 20, TX, V[st->vid].t, 780);
    tv(L_MX, ty + 36, 12, TX3, V[st->vid].meta);
    fill_circle(L_MX + 16, ty + 68, 16, C_CARD2);
    icon_me(L_MX + 16, ty + 68, 19, TX3);
    tbv(L_MX + 42, ty + 60, 15, TX, V[st->vid].up);
    tv(L_MX + 42, ty + 80, 11, TX3, "42.8 万粉丝 · 182 个视频");
    pill(L_MX + 200, ty + 54, 90, 32, PINK, "+ 关注", 14, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    const char *ops[4] = { "点赞", "投币", "收藏", "分享" };
    for (int i = 0; i < 4; i++) {
        int ccx = L_MX + 430 + i * 92;
        fill_circle(ccx, ty + 64, 17, C_CARD2);
        if (i == 0) icon_heart(ccx, ty + 64, 22, TX2);
        else if (i == 1) icon_coin(ccx, ty + 64, 22, TX2);
        else if (i == 2) icon_fav(ccx, ty + 64, 20, TX2);
        else icon_share(ccx, ty + 64, 20, TX2);
        tvc(ccx, ty + 94, 11, TX3, ops[i]);
    }
}

/* ============================ 竖屏 ============================ */

#define P_TOP   100
#define P_TAB   96
#define P_MX    29
#define P_CW    662

static Rect port_rot(void) { return R(PW - 22 - 58, 21, 58, 58); }

static int port_vh(void)
{
    int vh = 405;
    if (g_pl.open && g_pl.vw > 0) vh = g_pl.vh * PW / g_pl.vw;
    if (vh <= 0) vh = 405;
    if (vh > PH) vh = PH;
    return vh;
}

/* ---- 顶栏 / 底栏图标：全部按网页版 SVG 折线抄下来，24 viewBox 描边 ---- */

static void ic_tri(float ox, float oy, float sc, u32 c)
{   /* M9 6.3 v11.4 l9.4 -5.7 z */
    fill_tri((int)(ox + 9 * sc), (int)(oy + 6.3f * sc),
             (int)(ox + 9 * sc), (int)(oy + 17.7f * sc),
             (int)(ox + 18.4f * sc), (int)(oy + 12 * sc), c);
}

static void ic_search(float ox, float oy, float sc, u32 c)
{
    float sw = 2.1f * sc;
    stroke_circle((int)(ox + 11 * sc + .5f), (int)(oy + 11 * sc + .5f), (int)(7 * sc), (int)sw, c);
    float p[4] = { 16.5f, 16.5f, 21, 21 };
    path_stroke((int)ox, (int)oy, sc, sw, c, p, 2, 0);
}

static void ic_sun(float ox, float oy, float sc, u32 c)
{
    float sw = 1.7f * sc;
    stroke_circle((int)(ox + 12 * sc + .5f), (int)(oy + 12 * sc + .5f), (int)(4.2f * sc), (int)(sw + 0.4f), c);
    /* 8 根射线，每根单独描边（不能连成一条折线，否则会穿过圆心） */
    for (int i = 0; i < 8; i++) {
        float a = (float)i * 3.14159265f / 4.0f;
        float p[4] = { 12 + 7.4f * cosf(a), 12 + 7.4f * sinf(a),
                       12 + 9.6f * cosf(a), 12 + 9.6f * sinf(a) };
        path_stroke((int)ox, (int)oy, sc, sw, c, p, 2, 0);
    }
}

static void ic_rot(float ox, float oy, float sc, u32 c)
{   /* 竖机 + 横机两块，横机先用底色遮罩再描边（网页版 fill:var(--card2)）。
       两块合起来的墨迹包围盒在 24 视图框里是 x 0.6~20.8、y 2.2~17.0，
       中心 (10.7, 9.6) 而不是 (12, 12)，所以整体挪 (+1.3, +2.4) 做墨迹居中 */
    const float dx = 2.36f, dy = 3.46f;   /* 后一项是把 int 截断造成的 1.5px 残余偏差补掉 */
    float sw = 1.8f * sc;
    stroke_round((int)(ox + (12.6f + dx) * sc), (int)(oy + (2.2f + dy) * sc), (int)(8.2f * sc), (int)(14 * sc),
                 (int)(2.2f * sc), (int)sw, c);
    int x = (int)(ox + (0.6f + dx) * sc), y = (int)(oy + (9.4f + dy) * sc);
    int w = (int)(13 * sc), h = (int)(7.6f * sc), r = (int)(2.2f * sc);
    fill_round(x, y, w, h, r, C_CARD2);
    stroke_round(x, y, w, h, r, (int)sw, c);
}

static void ic_home(float ox, float oy, float sc, u32 c)
{   /* M3.5 10.2 L12 3.5 L20.5 10.2 V20 a1 1 0 01-1 1h-15 a1 1 0 01-1-1 v-9.8z */
    float p[16] = { 4.5f, 20.5f, 3.5f, 19.5f, 3.5f, 10.2f, 12, 3.5f,
                    20.5f, 10.2f, 20.5f, 19.5f, 19.5f, 20.5f, 4.5f, 20.5f };
    path_stroke((int)ox, (int)oy, sc, 1.9f * sc, c, p, 8, 1);
}

static void ic_grid(float ox, float oy, float sc, u32 c)
{
    float sw = 1.9f * sc;
    for (int i = 0; i < 4; i++) {
        float bx = (i & 1) ? 13.5f : 3.5f, by = (i & 2) ? 13.5f : 3.5f;
        stroke_round((int)(ox + bx * sc), (int)(oy + by * sc), (int)(7 * sc), (int)(7 * sc),
                     (int)(1.6f * sc), (int)(sw - 0.4f), c);
    }
}

static void ic_dyn(float ox, float oy, float sc, u32 c)
{   /* 圆 + 圈里的小三角，都是描边 */
    float sw = 1.9f * sc;
    stroke_circle((int)(ox + 12 * sc + .5f), (int)(oy + 12 * sc + .5f), (int)(8.5f * sc), (int)sw, c);
    float p[6] = { 10, 8.5f, 16, 12, 10, 15.5f };
    path_stroke((int)ox, (int)oy, sc, sw, c, p, 3, 1);
}

static void ic_fav(float ox, float oy, float sc, u32 c)
{   /* 书签绶带：M6.5 4.2 h11 a1 1 0 011 1 v15 l-6.5-4.3 L5.5 20.2 v-15 a1 1 0 011-1z */
    float sw = 1.9f * sc;
    float p[16] = { 6.5f, 4.2f, 17.5f, 4.2f, 18.5f, 5.2f, 18.5f, 20.2f,
                    12, 15.9f, 5.5f, 20.2f, 5.5f, 5.2f, 6.5f, 4.2f };
    path_stroke((int)ox, (int)oy, sc, sw, c, p, 8, 1);
}

static void ic_me(float ox, float oy, float sc, u32 c)
{
    float sw = 1.9f * sc;
    stroke_circle((int)(ox + 12 * sc + .5f), (int)(oy + 8.5f * sc + .5f), (int)(3.8f * sc), (int)sw, c);
    float p[50];
    int n = 0;
    for (int i = 0; i <= 24; i++) {
        float t = 3.14159265f * (float)i / 24.0f;
        p[n++] = 12.0f + 7.5f * cosf(t);
        p[n++] = 20.5f - 6.3f * sinf(t);
    }
    path_stroke((int)ox, (int)oy, sc, sw, c, p, n / 2, 0);
}


static int port_ttl_idx(const UiState *st)
{
    switch (st->page) {
    case PG_RECO: return 0;
    case PG_SECT: return 1;
    case PG_DYN:  return 2;
    case PG_FAV:  return 3;
    case PG_ME:   return 4;
    case PG_SET:  return 6;
    case PG_ABOUT:return 7;
    default:      return 5;
    }
}

static void port_topbar(const UiState *st)
{
    bool sub = (st->page == PG_SET || st->page == PG_ABOUT);
    int by = 21;                       /* (100-58)/2 */
    int rx = PW - 22;

    if (st->page == PG_RECO) {
        /* 信息流页：顶栏压在封面上，只留一层向下淡出的暗蒙版（网页版是毛玻璃头，这里用渐变等效） */
        for (int i = 0; i < 176; i++)
            fill_rect_a(0, i, PW, 1, 0x000000, 0x96 - 0x96 * i / 176);
    } else {
        fill_rect(0, 0, PW, P_TOP, GLASS);
        fill_rect(0, P_TOP - 1, PW, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    }

    if (sub) {
        /* 二级页：左侧返回箭头，不显示品牌方块 */
        const float bk[6] = { 8, 0, 0, 9, 8, 18 };
        path_stroke(24, 41, 2.0f, 2.6f, TX, bk, 3, 0);
        tbv(56, 50, 32, TX, PORT_TTL[port_ttl_idx(st)]);
        goto right_side;
    }

    /* 左：50×50 圆角 16 粉方块 + 白色播放三角（M9 6.3 v11.4 l9.4 -5.7z） */
    fill_round(19, 24, 56, 56, 19, RGBA(0xFB, 0x72, 0x99, 0x1C));
    fill_round(21, 25, 52, 52, 17, RGBA(0xFB, 0x72, 0x99, 0x2A));
    fill_round(22, 25, 50, 50, 16, RGBA(0xFB, 0x72, 0x99, 0xFF));
    fill_round(23, 26, 48, 22, 14, RGBA(0xFF, 0x93, 0xB4, 0x50));
    ic_tri(22 + 10, 25 + 10, 30.0f / 24.0f, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    /* 页面标题，margin-left 14 */
    tbv(86, 50, 32, TX, PORT_TTL[port_ttl_idx(st)]);

right_side:
    /* 右：搜索 / 登录（未登录）或头像 / 主题 / 旋转，gap 13，右留 22 */
    rx -= 58; fill_circle(rx + 29, by + 29, 29, C_CARD2);
    ic_rot(rx + 12, by + 12, 34.0f / 24.0f, TX2);   rx -= 13;
    rx -= 58; fill_circle(rx + 29, by + 29, 29, C_CARD2);
    ic_sun(rx + 14, by + 14, 30.0f / 24.0f, TX2);   rx -= 13;
    if (!st->logged) {
        int lw = text_w("登录", 22) + 44;
        if (lw < 88) lw = 88;
        fill_round(rx - lw, by, lw, 58, 29, PINK);
        tbc(rx - lw / 2, by + 29, 22, RGBA(0xFF, 0xFF, 0xFF, 0xFF), "登录");
        rx -= lw + 13;
    } else {
        rx -= 58;
        fill_circle(rx + 29, by + 29, 29, C_CARD2);
        icon_me(rx + 29, by + 29, 26, TX2);
        rx -= 13;
    }
    rx -= 58; fill_circle(rx + 29, by + 29, 29, C_CARD2);
    ic_search(rx + 14, by + 14, 30.0f / 24.0f, TX2);
}

static void port_tabs(const UiState *st)
{
    int y0 = PH - P_TAB;
    fill_rect(0, y0, PW, P_TAB, GLASS);
    fill_rect(0, y0, PW, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    for (int i = 0; i < 5; i++) {
        int cx = 72 + i * 144;
        bool on = (i == st->nav);
        u32 col = on ? PINK : TX3;
        int iy = y0 + 10;                    /* padding-top:10 */
        float sc = 38.0f / 24.0f;
        int ox = cx - 19;
        if (i == 0)      ic_home(ox, iy, sc, col);
        else if (i == 1) ic_grid(ox, iy, sc, col);
        else if (i == 2) ic_dyn(ox, iy, sc, col);
        else if (i == 3) ic_fav(ox, iy, sc, col);
        else             ic_me(ox, iy, sc, col);
        if (on) tbc(cx, iy + 38 + 5 + 10, 19, col, NAV_TXT[i]);
        else    tvc(cx, iy + 38 + 5 + 10, 19, col, NAV_TXT[i]);
    }
}

/* ---------------- 竖屏推荐流：整屏单条，上下滑吸附 ---------------- */

static void feed_item(int i, int y0, const UiState *st)
{
    cover(0, y0, PW, PH, i, 0, C_BLACK, false);
    fill_rect(0, y0, PW, PH, RGBA(0, 0, 0, 0x16));
    shade(0, y0, PW, PH, 0x4C, 0xC8);

    /* 封面中央的播放标记 */
    fill_circle(PW / 2, y0 + PH / 2, 56, RGBA(0, 0, 0, 0x44));
    icon_play(PW / 2, y0 + PH / 2, 42, RGBA(0xFF, 0xFF, 0xFF, 0xE6));

    {
        const char *tag = "片源演示";
        int tw = text_w(tag, 18) + 28;
        fill_round(PW - 24 - tw, y0 + 104, tw, 34, 16, RGBA(0xFB, 0x72, 0x99, 0x28));
        tvc(PW - 24 - tw / 2, y0 + 121, 18, PINK, tag);
    }

    /* 信息块从底栏上沿往上叠，别压到底栏 */
    int bot = y0 + PH - 180 - 12;   /* 对齐 .vinfo{bottom:180px} */
    {
        char like[24], cm[32];
        snprintf(like, sizeof(like), "%s", i == 0 ? "12.4 万" : "3.6 万");
        snprintf(cm, sizeof(cm), "%s", i == 0 ? "评论区 1.2 万" : "评论区 862");
        icon_heart(32, bot, 36, RGBA(0xFF, 0xFF, 0xFF, 0xEE));
        tv(60, bot, 23, RGBA(0xFF, 0xFF, 0xFF, 0xEE), like);
        int cx2 = 60 + text_w(like, 23) + 46;
        icon_comment(cx2, bot, 30, RGBA(0xFF, 0xFF, 0xFF, 0xEE));
        tv(cx2 + 24, bot, 23, RGBA(0xFF, 0xFF, 0xFF, 0xEE), cm);
    }

    text_clip(26, bot - 62, 31, RGBA(0xFF, 0xFF, 0xFF, 0xFF), V[i].t, PW - 52);

    {
        int ay = bot - 118;
        tbv(26, ay, 31, RGBA(0xFF, 0xFF, 0xFF, 0xFF), V[i].up);
        int nw = text_w(V[i].up, 31);
        fill_round(26 + nw + 14, ay - 20, 96, 40, 20, RGBA(0, 0, 0, 0x4A));
        stroke_round(26 + nw + 14, ay - 20, 96, 40, 20, 2, PINK);
        tvc(26 + nw + 14 + 48, ay, 21, PINK, "+ 关注");
    }
    (void)st;
}

static void port_feed(const UiState *st)
{
    int dy = st->feed_dy;
    if (dy > 0) dy = 0;
    if (dy < -PH) dy = -PH;
    feed_item(st->sel, dy, st);
    if (dy < 0 && st->sel + 1 < NV) feed_item(st->sel + 1, dy + PH, st);
    if (dy > 0 && st->sel > 0)      feed_item(st->sel - 1, dy - PH, st);
}

/* ---------------- 竖屏分区：2 列版块卡 ---------------- */

static void port_section(const UiState *st)
{
    for (int i = 0; i < 12; i++) {
        int c = i % 2, r = i / 2;
        int x = P_MX + c * 341, y = P_TOP + 26 + r * 146, w = 321, h = 126;
        if (y + h > PH - P_TAB - 10) break;
        fill_round(x, y, w, h, 24, C_CARD);
        stroke_round(x, y, w, h, 24, 1, RGBA(0xFF, 0xFF, 0xFF, 0x12));

        fill_round(x + 24, y + h / 2 - 39, 78, 78, 22, (CATS_COL[i] & 0x00FFFFFF) | 0x40000000);
        cat_icon(i, x + 24 + (78 - 42) / 2.0f, y + h / 2 - 21.0f, 42.0f / 24.0f, CATS_COL[i]);
        tbv(x + 122, y + h / 2 - 16, 27, TX, CATS[i]);
        tv(x + 122, y + h / 2 + 18, 19, TX3, CATS_SUB[i]);

        if (i == st->cat) {
            stroke_round(x, y, w, h, 24, 2, PINK);
            stroke_round(x - 3, y - 3, w + 6, h + 6, 27, 1, RGBA(0xFB, 0x72, 0x99, 0x55));
        }
    }
}

/* ---------------- 竖屏动态：单列卡 ---------------- */

static int port_dyn_card_h(void) { return 376; }

/* 视频卡片底部数据行：播放 / 点赞 / 评论 */
static void vid_stats(int x, int cy, int vid, int idx, int sz, u32 c)
{
    char b[40];
    int cx = x;
    icon_play(cx + sz * 4 / 10, cy, sz * 7 / 10, c);
    snprintf(b, sizeof(b), "%s", V[vid].pl);
    tv(cx + sz * 9 / 10, cy, sz, c, b);
    cx += sz * 9 / 10 + text_w(b, sz) + sz;

    icon_heart(cx + sz / 2, cy, sz + 2, c);
    snprintf(b, sizeof(b), "%s", DY_LIKE[idx % 6]);
    tv(cx + sz + 4, cy, sz, c, b);
    cx += sz + 4 + text_w(b, sz) + sz;

    icon_comment(cx + sz / 2, cy, sz + 2, c);
    snprintf(b, sizeof(b), "%s", DY_CMT[idx % 6]);
    tv(cx + sz + 4, cy, sz, c, b);
}

static void port_dynamic(const UiState *st)
{
    int oy = -st->sy;
    for (int i = 0; i < 6; i++) {
        int y = P_TOP + 26 + i * (port_dyn_card_h() + 20) + oy;
        int x = P_MX, w = P_CW, h = port_dyn_card_h();
        if (y + h < P_TOP || y > PH - P_TAB) continue;

        fill_round(x, y, w, h, 24, C_CARD);
        stroke_round(x, y, w, h, 24, 1, RGBA(0xFF, 0xFF, 0xFF, 0x12));

        fill_circle(x + 64, y + 64, 38, C_CARD2);
        icon_me(x + 64, y + 64, 42, TX3);
        tbv(x + 122, y + 52, 25, TX, DYNS[i].up);
        tv(x + 122, y + 84, 19, TX3, DYNS[i].when);

        text_wrap(x + 26, y + 122, 24, RGBA(0xE8, 0xE8, 0xEE, 0xFF), DYNS[i].text, w - 52, 2, 37);

        int vy0 = y + 200;
        fill_round(x + 26, vy0, w - 52, 142, 16, C_CARD2);
        cover(x + 38, vy0 + 12, 210, 118, DYNS[i].vid, 12, C_CARD2, false);
        dur_badge(x + 38, vy0 + 12, 210, 118, V[DYNS[i].vid].dur, 16);
        text_wrap(x + 262, vy0 + 16, 22, TX, V[DYNS[i].vid].t, w - 300, 2, 30);
        vid_stats(x + 262, vy0 + 114, DYNS[i].vid, i, 18, TX3);

        if (i == st->sel) stroke_round(x - 3, y - 3, w + 6, h + 6, 27, 2, PINK);
    }
}

/* ---------------- 竖屏收藏：收藏夹 tab + 2 列卡 ---------------- */

static void port_fav(const UiState *st)
{
    const char *tabs[4] = { "默认收藏夹", "纪录片", "游戏实况", "音乐现场" };
    int cx = P_MX;
    for (int i = 0; i < 4; i++) {
        bool on = (i == 0);
        int sz = on ? 24 : 22;
        int tw = text_w(tabs[i], sz);
        int y = P_TOP + 24;
        if (on) tbv(cx, y, sz, TX, tabs[i]); else tv(cx, y, sz, TX2, tabs[i]);
        if (on) fill_round(cx, y + sz + 10, tw, 4, 2, PINK);   /* 下划线跟文字同宽 */
        cx += tw + 26;
    }

    int gy = P_TOP + 26 + 54;
    for (int k = 0; k < 6; k++) {
        int c = k % 2, r = k / 2;
        int x = P_MX + c * 341, y = gy + r * 309;
        int i = FAV_IDX[k];
        if (y + 290 > PH - P_TAB - 10) break;
        cover(x, y, 321, 186, i, 16, C_BG, true);
        dur_badge(x, y, 321, 186, V[i].dur, 16);
        text_wrap(x, y + 198, 22, TX, V[i].t, 321, 2, 30);
        char s[80];
        snprintf(s, sizeof(s), "@%s · %s播放", V[i].up, V[i].pl);
        tv(x, y + 266, 18, TX3, s);
        if (k == st->sel) stroke_round(x - 2, y - 2, 325, 190, 18, 3, PINK);
    }
}

/* ---------------- 竖屏我的 ---------------- */

static void port_me(const UiState *st)
{
    int x = P_MX, y = P_TOP + 26, w = P_CW;

    fill_round(x, y, w, 308, 26, C_CARD);
    stroke_round(x, y, w, 308, 26, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));
    fill_circle(x + 91, y + 91, 59, C_CARD2);
    stroke_circle(x + 91, y + 91, 59, 3, RGBA(0xFF, 0xFF, 0xFF, 0xD8));
    icon_me(x + 91, y + 91, 62, TX3);

    /* 文字列从头像右缘（x+150）再留 34，三行整体垂直居中于头像中心 */
    int tx = x + 184;
    tbv(tx, y + 56, 32, TX, st->logged ? "陈可儿" : "未登录");
    tv(tx, y + 90, 18, TX3, st->logged ? "UID 10750208" : "同步收藏 · 历史 · 追番");
    if (st->logged) {
        pill(tx, y + 108, 62, 34, RGBA(0xFB, 0x72, 0x99, 0x2E), "LV6", 18, PINK);
        pill(tx + 72, y + 108, 86, 34, RGBA(0xFF, 0xFF, 0xFF, 0x12), "大会员", 18, TX);
    } else {
        pill(tx, y + 112, 176, 44, PINK, "登录 / 注册", 20, RGBA(0xFF, 0xFF, 0xFF, 0xFF));
    }

    /* 分隔线：不顶满，只占卡宽 80%，居中 */
    fill_rect(x + 32, y + 193, w - 64, 1, RGBA(0xFF, 0xFF, 0xFF, 0x16));   /* 左端对齐头像最左缘 */

    const char *sn[3] = { "关注", "粉丝", "获赞" };
    const char *sv[3] = { "128", "2.4万", "18.6万" };
    for (int i = 0; i < 3; i++) {
        int cx = x + (w * (2 * i + 1)) / 6;   /* 三等分列的中心，数字与标签都居中 */
        tbc(cx, y + 244, 29, TX, sv[i]);
        tvc(cx, y + 280, 19, TX3, sn[i]);
    }

    int ly = y + 332;   /* 与上方 hero 卡间距 24（原 12 翻倍） */
    const char *mn[5] = { "历史记录", "稍后再看", "我的投稿", "设置", "关于本机" };
    const char *ms[5] = { "今天看过 12 条", "37 个视频", "6 个视频", "外观 · 播放 · 系统", "BiliPocket 1.5.5" };
    fill_round(x, ly, w, 5 * 132, 36, C_CARD);
    stroke_round(x, ly, w, 5 * 132, 36, 1, RGBA(0xFF, 0xFF, 0xFF, 0x12));
    for (int i = 0; i < 5; i++) {
        int ry = ly + i * 132;
        if (i) fill_rect(x + 32, ry, w - 64, 1, RGBA(0xFF, 0xFF, 0xFF, 0x0E));
        fill_round(x + 30, ry + 32, 68, 68, 22, C_CARD2);
        int icx = x + 64, icy = ry + 66;
        if (i == 0) icon_clock(icx, icy, 30, TX2);
        else if (i == 1) icon_fav(icx, icy, 27, TX2);
        else if (i == 2) icon_download(icx, icy, 30, TX2);
        else if (i == 3) icon_sliders(icx, icy, 30, TX2);
        else icon_comment(icx, icy, 28, TX2);
        tbv(x + 122, ry + 54, 29, TX, mn[i]);
        tv(x + 122, ry + 90, 21, TX3, ms[i]);
        icon_next(x + w - 46, ry + 66, 22, TX3);
        if (i == st->sel) stroke_round(x, ry, w, 132, 20, 2, PINK);  /* 左右贴卡片外沿，上下压行边界线 */
    }
}

/* ---------------- 竖屏播放页 ---------------- */

static void port_play(const UiState *st)
{
    int vh = port_vh();
    bool full = (vh > PH * 3 / 5);

    if (g_pl.open && player_has_frame()) {
        fill_rect(0, 0, PW, vh, C_BLACK);
        player_blit();
        if (player_buffering()) buf_overlay(0, 0, PW, vh);
    } else if (g_pl.open) {
        fill_rect(0, 0, PW, vh, RGBA(0x08, 0x08, 0x0C, 0xFF));
        spin_draw(PW / 2, vh / 2 - 16, 1.0f);
        tvc(PW / 2, vh / 2 + 34, 19, TX,
            player_buffering() ? "缓冲中…" : "正在加载…");
    } else {
        cover(0, 0, PW, vh, st->vid, 0, C_BLACK, true);
        fill_rect(0, 0, PW, vh, RGBA(0, 0, 0, 0x66));
        if (g_pl_err[0]) {
            tbc(PW / 2, vh / 2 - 30, 24, TX, "这个视频没打开");
            text_clip(34, vh / 2 + 4, 15, TX2, g_pl_err, PW - 68);
            tbc(PW / 2, vh / 2 + 44, 15, PINK, "按 Y 看调试信息");
        } else {
            fill_circle(PW / 2, vh / 2 - 16, 32, C_CARD2);
            icon_play(PW / 2 + 2, vh / 2 - 16, 24, RGBA(0xFF, 0xFF, 0xFF, 0x55));
            tbc(PW / 2, vh / 2 + 40, 20, TX,
                g_load_msg[0] ? g_load_msg : "正在加载…");
        }
    }

    fill_circle(44, 46, 22, RGBA(0, 0, 0, 0x70));
    icon_back(44, 46, 18, TX);
    text_clip(80, 34, 17, TX, V[st->vid].t, PW - 140);

    if (full) return;

    int oy = -st->sy;
    int ty = vh + 22 + oy;
    text_wrap(26, ty, 28, TX, V[st->vid].t, PW - 52, 2, 38);
    tv(26, ty + 88, 19, TX3, V[st->vid].meta);
    fill_rect(26, ty + 108, PW - 52, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));

    int uy = ty + 126;
    fill_circle(64, uy + 38, 38, C_CARD2);
    icon_me(64, uy + 38, 42, TX3);
    tbv(118, uy + 28, 25, TX, V[st->vid].up);
    tv(118, uy + 60, 18, TX3, "42.8 万粉丝 · 182 个视频");
    pill(PW - 26 - 110, uy + 20, 110, 40, PINK, "+ 关注", 18, RGBA(0xFF, 0xFF, 0xFF, 0xFF));

    text_wrap(26, uy + 96, 21, RGBA(0xC8, 0xC8, 0xD2, 0xFF),
              "简介：这期把散热改装全过程拍下来了，工具清单放在置顶评论。", PW - 52, 2, 32);

    /* ---- 评论区 ---- */
    int qy = uy + 96 + 2 * 32 + 20;
    fill_rect(26, qy, PW - 52, 1, RGBA(0xFF, 0xFF, 0xFF, 0x10));
    int qh = qy + 16;
    tbv(26, qh + 12, 22, TX, "评论");
    tv(26 + text_w("评论", 22) + 12, qh + 12, 17, TX3, "1.2 万");
    for (int i = 0; i < 3; i++) {
        int y = qh + 40 + i * 96;
        fill_circle(56, y + 26, 20, C_CARD2);
        icon_me(56, y + 26, 24, TX3);
        tbv(88, y + 14, 16, TX2, CM_UP[i]);
        text_wrap(88, y + 34, 17, RGBA(0xD8, 0xD8, 0xDE, 0xFF), CMTS[i], PW - 140, 2, 24);
        tv(88, y + 74, 13, TX3, "12 分钟前 · 点赞 246");
    }

    int ry = qh + 40 + 3 * 96 + 38;
    tbv(26, ry, 24, TX, "相关推荐");
    for (int i = 0; i < 3; i++) {
        int y = ry + 44 + i * 190;
        if (y + 180 > PH) break;
        int vi = (st->vid + i + 1) % NV;
        fill_round(26, y, PW - 52, 178, 16, C_CARD);
        cover(38, y + 12, 250, 154, vi, 12, C_CARD, true);
        dur_badge(38, y + 12, 250, 154, V[vi].dur, 16);
        /* 标题顶对齐封面上沿，最多两行（末行自动省略） */
        text_wrap(304, y + 12, 22, TX, V[vi].t, PW - 372, 2, 30);
        /* UP 名单独一行，压在数据行上面 */
        tv(304, y + 128, 17, TX3, V[vi].up);
        /* 播放 / 评论 / 点赞 一行，底对齐封面下沿（y+166） */
        char s[96];
        snprintf(s, sizeof(s), "%s 播放 · %s 评论 · %s 赞",
                 V[vi].pl, DY_CMT[vi % 6], DY_LIKE[vi % 6]);
        text_clip(304, y + 151, 15, TX3, s, PW - 372);
    }
}

/* ============================ 控制条 ============================ */

void ui_bar(const UiState *st, UiBar *b)
{
    memset(b, 0, sizeof(*b));
    if (st->mode == MODE_LAND) {
        Rect v = st->full ? R(0, 0, SCR_W, SCR_H) : land_video_rect();
        int y = v.y + v.h - 34;
        b->y = y;
        b->play_x = v.x + 32;
        b->play_y = y;
        b->play_r = 20;
        b->px0 = v.x + 172;
        b->px1 = v.x + v.w - 236;
        b->vol_x = v.x + v.w - 100;
        b->vbot = y - 34;
        b->vtop = y - 34 - 96;
        b->full_x = v.x + v.w - 42;
        b->full_y = y;
    } else {
        int vh = port_vh();
        int y = (vh > PH * 3 / 5) ? PH - 106 : vh - 30;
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

    if (st->mode == MODE_LAND) {
        Rect v = st->full ? R(0, 0, SCR_W, SCR_H) : land_video_rect();
        fill_rect(v.x, y - 54, v.w, v.h - (y - 54 - v.y), RGBA(0, 0, 0, 0x55));
    } else {
        fill_rect(0, y - 44, PW, 74, RGBA(0, 0, 0, 0x55));
    }

    fill_circle(b.play_x, b.play_y, b.play_r, RGBA(0, 0, 0, 0x88));
    if (g_pl.playing) icon_pause(b.play_x, b.play_y, 18, TX);
    else icon_play(b.play_x + 1, b.play_y, 18, TX);

    char t1[16], t2[16];
    int s1 = (int)(g_pl.pos < 0 ? 0 : g_pl.pos);
    int s2 = (int)(g_pl.dur < 0 ? 0 : g_pl.dur);
    snprintf(t1, sizeof(t1), "%02d:%02d", s1 / 60, s1 % 60);
    snprintf(t2, sizeof(t2), "%02d:%02d", s2 / 60, s2 % 60);
    int ts = st->mode == MODE_LAND ? 14 : 15;
    int tx0 = b.play_x + b.play_r + 12;
    tv(tx0, y, ts, TX, t1);
    int w1 = text_w(t1, ts);
    tv(tx0 + w1 + 5, y, ts, RGBA(0xFF, 0xFF, 0xFF, 0x70), "/");
    tv(tx0 + w1 + 13, y, ts, RGBA(0xFF, 0xFF, 0xFF, 0x70), t2);

    int ph = st->mode == MODE_LAND ? 4 : 5;
    fill_round(b.px0, y - ph / 2, b.px1 - b.px0, ph, ph / 2, RGBA(0xFF, 0xFF, 0xFF, 0x3A));
    double p = g_pl.dur > 0 ? g_pl.pos / g_pl.dur : 0;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    int fw = (int)((b.px1 - b.px0) * p);
    if (fw > 2) fill_round(b.px0, y - ph / 2, fw, ph, ph / 2, PINK);
    fill_circle(b.px0 + fw, y, st->mode == MODE_LAND ? 8 : 10, PINK);

    if (st->mode == MODE_LAND) {
        fill_round(b.px1 + 22, y - 15, 56, 30, 15, RGBA(0, 0, 0, 0x80));
        tvc(b.px1 + 50, y, 14, TX, "1.0x");

        fill_circle(b.vol_x, y, 18, RGBA(0, 0, 0, 0x80));
        if (g_pl.volume < 0.005f) icon_mute(b.vol_x, y, 22, TX);
        else icon_speaker(b.vol_x, y, 22, TX);
        if (st->vol_show) {
            fill_round(b.vol_x - 13, b.vbot - 96, 26, 96, 13, RGBA(0, 0, 0, 0xB4));
            fill_round(b.vol_x - 3, b.vbot - 86, 6, 76, 3, RGBA(0xFF, 0xFF, 0xFF, 0x33));
            int fh = (int)(76 * g_pl.volume);
            if (fh > 2) fill_round(b.vol_x - 3, b.vbot - 10 - fh, 6, fh, 3, PINK);
            fill_circle(b.vol_x, b.vbot - 10 - fh, 7, TX);
        }

        fill_circle(b.full_x, y, 18, RGBA(0, 0, 0, 0x80));
        icon_full(b.full_x, y, 22, TX);
    } else {
        fill_circle(b.full_x, y, 18, RGBA(0, 0, 0, 0x80));
        icon_full(b.full_x, y, 22, TX);
    }
}


/* ============================ 设置 / 关于 ============================ */

/* kind: 0 纯值  1 粉色值  2 开关(开)  3 开关(关)  4 带箭头 */
typedef struct { const char *lb, *ds, *val; int kind; } SRow;

static void srow_base(int x, int y, int w, int h, const SRow *r, int lb_sz, int ds_sz, int val_sz, bool line)
{
    if (line) fill_rect(x, y + h - 1, w, 1, RGBA(0xFF, 0xFF, 0xFF, 0x10));
    if (r->ds) {
        /* 两行文字整体以行中线 cy 居中，与右侧单行值同一水平线 */
        tv(x, y + h / 2 - 13, lb_sz, TX, r->lb);
        tv(x, y + h / 2 + 13, ds_sz, TX3, r->ds);
    } else {
        tv(x, y + h / 2, lb_sz, TX, r->lb);
    }
    int rx = x + w, cy = y + h / 2;
    if (r->kind == 2 || r->kind == 3) {
        bool on = (r->kind == 2);
        /* 轨道 60×32；白圆 r12 → 上下留 4，左右留 6（左右 = 上下 ×1.5） */
        fill_round(rx - 60, cy - 16, 60, 32, 16, on ? PINK : RGBA(0x3A, 0x3D, 0x43, 0xFF));
        fill_circle(rx - (on ? 18 : 42), cy, 12, RGBA(0xFF, 0xFF, 0xFF, 0xFF));
    } else if (r->val && r->val[0]) {
        bool arrow = (r->kind == 4);
        int tw = text_w(r->val, val_sz);
        int right = rx - (arrow ? 15 : 0);
        if (r->kind == 1) tbv(right - tw, cy, val_sz, PINK, r->val);   /* 粗体也按墨迹居中 */
        else              tv(right - tw, cy, val_sz, TX3, r->val);
        if (arrow) {                       /* 箭头跟值同排、放值右边 */
            const float cv[6] = { 0, 0, 5, 6, 0, 12 };
            path_stroke(rx - 8, cy - 8, 1.3f, 1.8f, TX3, cv, 3, 0);
        }
    }
}

static void sec_title(int x, int y, int sz, const char *t)
{
    tv(x + 6, y, sz, TX2, t);
}

/* 一个卡片盒：rows 逐行画，返回占用的高度 */
static int box_rows(int x, int y, int w, const SRow *rs, int n, int rowh, int pad,
                    int lb_sz, int ds_sz, int val_sz, int radius)
{
    int h = n * rowh + pad * 2;
    fill_round(x, y, w, h, radius, C_CARD);
    stroke_round(x, y, w, h, radius, 1, RGBA(0xFF, 0xFF, 0xFF, 0x12));
    for (int i = 0; i < n; i++)
        srow_base(x + 24, y + pad + i * rowh, w - 48, rowh, &rs[i], lb_sz, ds_sz, val_sz, i < n - 1);
    return h;
}

/* ---- 竖屏 ---- */
static void port_set(const UiState *st)
{
    (void)st;
    int x = P_MX, w = P_CW, y = P_TOP + 12;

    static const SRow r1[3] = {
        { "主题", "跟随系统 · 当前夜间", "夜间", 1 },
        { "界面动效", NULL, NULL, 2 },
        { "字号", "三档可调 · 影响全站文字", "标准", 4 },
    };
    static const SRow r2[3] = {
        { "默认清晰度", NULL, "1080P 高码率", 4 },
        { "自动连播", NULL, NULL, 2 },
        { "弹幕显示", NULL, NULL, 2 },
    };
    static const SRow r3[3] = {
        { "调试模式", "打开后左下角出现调试入口", NULL, 3 },
        { "清除缓存", NULL, "1.24 GB", 0 },
        { "关于本机", NULL, "v1.5.5", 4 },
    };
    sec_title(x, y + 22, 18, "外观");   y += 44;
    y += box_rows(x, y, w, r1, 3, 84, 8, 21, 14, 18, 22) + 26;
    sec_title(x, y + 22, 18, "播放");   y += 44;
    y += box_rows(x, y, w, r2, 3, 84, 8, 21, 14, 18, 22) + 26;
    sec_title(x, y + 22, 18, "存储与关于"); y += 44;
    box_rows(x, y, w, r3, 3, 84, 8, 21, 14, 18, 22);
}

static void port_about(const UiState *st)
{
    (void)st;
    int x = P_MX, w = P_CW, y = P_TOP + 12;

    static const SRow d[6] = {
        { "主机型号", NULL, "HAC-001 · 初代", 0 },
        { "系统固件", NULL, "19.0.1", 0 },
        { "自定义固件", NULL, "Atmosphère 1.7.1", 0 },
        { "处理器", NULL, "Tegra X1 · A57 ×4", 0 },
        { "内存", NULL, "4 GB", 0 },
        { "屏幕", NULL, "1280 × 720 · 60Hz", 0 },
    };
    static const SRow dc[4] = {
        { "H.264 / AVC", NULL, "硬解", 1 },
        { "H.265 / HEVC", NULL, "硬解", 1 },
        { "VP8 / VP9", NULL, "硬解", 1 },
        { "AV1", NULL, "软解回退", 0 },
    };
    static const SRow run[3] = {
        { "近 7 天回退", NULL, "3 次 · 均为 AV1 源", 0 },
        { "平均解码耗时", NULL, "6.2 ms", 0 },
        { "缓存占用", NULL, "1.24 GB", 0 },
    };
    sec_title(x, y + 22, 18, "设备");   y += 44;
    y += box_rows(x, y, w, d, 6, 64, 8, 20, 14, 18, 22) + 24;
    sec_title(x, y + 22, 18, "解码能力"); y += 44;
    y += box_rows(x, y, w, dc, 4, 64, 8, 20, 14, 18, 22) + 24;
    sec_title(x, y + 22, 18, "运行状态"); y += 44;
    box_rows(x, y, w, run, 3, 64, 8, 20, 14, 18, 22);
}

/* ---- 横屏：两列 ---- */
static void land_set(const UiState *st)
{
    (void)st;
    int cw = 560, ly = L_MY + 4, ry = L_MY + 4;
    int lx = L_MX, rx = L_MX + cw + 24;

    static const SRow r1[3] = {
        { "主题", "跟随系统 · 当前夜间", "夜间", 1 },
        { "界面动效", NULL, NULL, 2 },
        { "字号", "三档可调 · 影响全站文字", "标准", 4 },
    };
    static const SRow r2[3] = {
        { "默认清晰度", NULL, "1080P 高码率", 4 },
        { "自动连播", NULL, NULL, 2 },
        { "弹幕显示", NULL, NULL, 2 },
    };
    static const SRow r3[3] = {
        { "调试模式", "打开后左下角出现调试入口", NULL, 3 },
        { "清除缓存", NULL, "1.24 GB", 0 },
        { "关于本机", NULL, "v1.5.5", 4 },
    };
    static const char *keys[8][2] = {
        { "A", "确认 / 播放" }, { "B", "返回 / 关闭" },
        { "X", "搜索" },        { "Y", "收藏本条" },
        { "L R", "横竖屏切换" }, { "ZL ZR", "上一页 / 下一页" },
        { "+", "打开菜单" },     { "−", "返回首页" },
    };

    sec_title(lx, ly + 20, 17, "外观");  ly += 40;
    ly += box_rows(lx, ly, cw, r1, 3, 64, 6, 20, 14, 17, 22) + 22;
    sec_title(lx, ly + 20, 17, "播放");  ly += 40;
    box_rows(lx, ly, cw, r2, 3, 64, 6, 20, 14, 17, 22);

    sec_title(rx, ry + 20, 17, "存储与关于"); ry += 40;
    ry += box_rows(rx, ry, cw, r3, 3, 64, 6, 20, 14, 17, 22) + 22;
    sec_title(rx, ry + 20, 17, "按键");  ry += 40;
    int bh = 204;                        /* 与左侧「播放」盒子同高（3×64+12） */
    fill_round(rx, ry, cw, bh, 22, C_CARD);
    stroke_round(rx, ry, cw, bh, 22, 1, RGBA(0xFF, 0xFF, 0xFF, 0x12));
    for (int i = 0; i < 8; i++) {
        int cx = rx + 24 + (i % 2) * 264, cy = ry + 25 + (i / 2) * 51;
        const char *k = keys[i][0];
        int kw = text_w(k, 14) + 22;
        fill_round(cx, cy - 16, kw, 32, 10, RGBA(0xFF, 0xFF, 0xFF, 0x14));
        tvc(cx + kw / 2, cy, 14, TX, k);
        tv(cx + kw + 12, cy, 16, TX2, keys[i][1]);
    }
}

static void land_about(const UiState *st)
{
    (void)st;
    int cw = 560, ly = L_MY + 4, ry = L_MY + 4;
    int lx = L_MX, rx = L_MX + cw + 24;

    static const SRow d[6] = {
        { "主机型号", NULL, "HAC-001 · 初代", 0 },
        { "系统固件", NULL, "19.0.1", 0 },
        { "自定义固件", NULL, "Atmosphère 1.7.1", 0 },
        { "处理器", NULL, "Tegra X1 · A57 ×4", 0 },
        { "内存", NULL, "4 GB", 0 },
        { "屏幕", NULL, "1280 × 720 · 60Hz", 0 },
    };
    static const SRow dc[4] = {
        { "H.264 / AVC", NULL, "硬解", 1 },
        { "H.265 / HEVC", NULL, "硬解", 1 },
        { "VP8 / VP9", NULL, "硬解", 1 },
        { "AV1", NULL, "软解回退", 0 },
    };
    static const SRow run[3] = {
        { "近 7 天回退", NULL, "3 次 · 均为 AV1 源", 0 },
        { "平均解码耗时", NULL, "6.2 ms", 0 },
        { "缓存占用", NULL, "1.24 GB", 0 },
    };
    sec_title(lx, ly + 20, 17, "设备");  ly += 40;
    box_rows(lx, ly, cw, d, 6, 96, 6, 20, 14, 18, 22);   /* 与右列两块合计等高 */

    sec_title(rx, ry + 20, 17, "解码能力"); ry += 40;
    ry += box_rows(rx, ry, cw, dc, 4, 66, 6, 20, 14, 18, 22) + 22;
    sec_title(rx, ry + 20, 17, "运行状态"); ry += 40;
    box_rows(rx, ry, cw, run, 3, 66, 6, 20, 14, 18, 22);
}

/* ---------------------------- 调试 ---------------------------- */

static void draw_debug(const UiState *st)
{
    int w = st->mode == MODE_LAND ? 800 : PW - 40;
    int h = 300, x = 20;
    int y = st->mode == MODE_LAND ? 100 : 168;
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
    snprintf(l[6], sizeof(l[6]), "touch %d,%d n=%d  sy %d/%d",
             st->touch_x, st->touch_y, st->touch_n, st->sy, st->sy_max);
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
        *cx = sy;
        *cy = (PH - 1) - sx;
    } else {
        *cx = sx;
        *cy = sy;
    }
}

UiHit ui_hit(const UiState *st, int x, int y)
{
    UiHit h;
    h.kind = HIT_NONE;
    h.idx = 0;

    if (st->dlg == 1) { h.kind = HIT_BACK; return h; }   /* 弹窗期间只认关闭 */

    if (st->mode == MODE_LAND && st->page == PG_PLAY && st->full) {
        if (st->show_ctl) {
            UiBar fb;
            ui_bar(st, &fb);
            if (rect_hit(fb.full_x - 22, fb.full_y - 22, 44, 44, x, y)) { h.kind = HIT_FULL; return h; }
            if (rect_hit(fb.play_x - fb.play_r, fb.play_y - fb.play_r, fb.play_r * 2, fb.play_r * 2, x, y)) {
                h.kind = HIT_PLAYPAUSE; return h;
            }
            if (rect_hit(fb.px0 - 30, fb.y - 16, fb.px1 - fb.px0 + 60, 32, x, y)) { h.kind = HIT_SEEK; return h; }
            if (st->vol_show && rect_hit(fb.vol_x - 16, fb.vtop - 8, 32, fb.vbot - fb.vtop + 16, x, y)) {
                h.kind = HIT_VOLSLIDE; return h;
            }
            if (rect_hit(fb.vol_x - 20, fb.y - 20, 40, 40, x, y)) { h.kind = HIT_VOL; return h; }
        }
        return h;   /* HIT_NONE：由 main 当作「点一下切控件」 */
    }

    if (st->mode == MODE_LAND) {
        int step = (SCR_H - L_TOP) / 5;
        for (int i = 0; i < 5; i++)
            if (rect_hit(0, L_TOP + step * i, L_SIDE, step, x, y)) { h.kind = HIT_NAV; h.idx = i; return h; }
        if (y < L_TOP) {
            int rx = SCR_W - 24;
            if (rect_hit(rx - 42, 22, 44, 44, x, y)) { h.kind = HIT_ROTATE; return h; }
            rx -= 48;
            if (rect_hit(rx - 42, 22, 44, 44, x, y)) { h.kind = HIT_AVATAR; return h; }
            rx -= 48;
            if (rect_hit(rx - 82, 20, 86, 48, x, y)) { h.kind = HIT_LOGIN; return h; }
            rx -= 90;
            if (rect_hit(rx - 254, 18, 258, 52, x, y)) { h.kind = HIT_SEARCH; return h; }
            return h;
        }
    } else {
        if (y < P_TOP) {
            /* 顶栏四个钮：旋转 / 主题 / 登录(或头像) / 搜索，顺序与 port_topbar 一致 */
            int rx = PW - 22;
            rx -= 58;
            if (rect_hit(rx, 21, 58, 58, x, y)) { h.kind = HIT_ROTATE; return h; }
            rx -= 13 + 58;
            if (rect_hit(rx, 21, 58, 58, x, y)) return h;   /* 主题钮：原生端暂无主题切换，先不吃动作 */
            rx -= 13;
            if (!st->logged) {
                int lw = text_w("登录", 22) + 44;
                if (lw < 88) lw = 88;
                if (rect_hit(rx - lw, 21, lw, 58, x, y)) { h.kind = HIT_LOGIN; return h; }
                rx -= lw + 13;
            } else {
                rx -= 58;
                if (rect_hit(rx, 21, 58, 58, x, y)) { h.kind = HIT_AVATAR; return h; }
                rx -= 13;
            }
            rx -= 58;
            if (rect_hit(rx, 21, 58, 58, x, y)) { h.kind = HIT_SEARCH; return h; }
            return h;
        }
        if (y >= PH - P_TAB) {
            int i = x / 144;
            if (i < 0) i = 0;
            if (i > 4) i = 4;
            h.kind = HIT_NAV; h.idx = i; return h;
        }
    }

    if (st->page == PG_PLAY) {
        if (st->mode == MODE_PORT && rect_hit(22, 24, 44, 44, x, y)) { h.kind = HIT_BACK; return h; }
        if (st->show_ctl) {
            UiBar b;
            ui_bar(st, &b);
            if (rect_hit(b.play_x - b.play_r - 6, b.play_y - b.play_r - 6,
                         b.play_r * 2 + 12, b.play_r * 2 + 12, x, y)) { h.kind = HIT_PLAYPAUSE; return h; }
            if (rect_hit(b.px0 - 14, b.y - 18, b.px1 - b.px0 + 28, 36, x, y)) { h.kind = HIT_SEEK; return h; }
            if (st->mode == MODE_LAND && st->vol_show &&
                rect_hit(b.vol_x - 16, b.vtop - 8, 32, b.vbot - b.vtop + 16, x, y)) {
                h.kind = HIT_VOLSLIDE; return h;
            }
            if (st->mode == MODE_LAND && rect_hit(b.vol_x - 20, b.y - 20, 40, 40, x, y)) {
                h.kind = HIT_VOL; return h;
            }
            if (rect_hit(b.full_x - 22, b.full_y - 22, 44, 44, x, y)) { h.kind = HIT_FULL; return h; }
        }
        if (st->mode == MODE_LAND && rect_hit(L_MX, L_MY, 800, 450, x, y)) { h.kind = HIT_ITEM; h.idx = -1; return h; }
        return h;
    }

    if (st->mode == MODE_LAND) {
        if (st->page == PG_RECO) {
            for (int i = 0; i < NV; i++) {
                Rect r = land_card_rect(i);
                if (rect_hit(r.x, r.y, r.w, r.h, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
            }
        } else if (st->page == PG_SECT) {
            for (int i = 0; i < 12; i++) {
                int c = i % 4, r = i / 4;
                if (rect_hit(L_MX + c * 292, L_MY + r * 186, 268, 168, x, y)) { h.kind = HIT_CAT; h.idx = i; return h; }
            }
        } else if (st->page == PG_DYN) {
            for (int i = 0; i < 6; i++) {
                int yy = L_MY + i * (LD_H + LD_GAP);
                if (yy + LD_H > SCR_H - 12) break;
                if (rect_hit(ld_x(), yy, LD_W, LD_H, x, y)) { h.kind = HIT_ITEM; h.idx = DYNS[i].vid; return h; }
            }
        } else if (st->page == PG_FAV) {
            for (int k = 0; k < 6; k++) {
                int c = k % 4, r = k / 4;
                if (rect_hit(L_MX + 6 + c * (L_CW + L_GAP), L_MY + 56 + r * (L_CH + L_GAP), L_CW, L_CH, x, y)) {
                    h.kind = HIT_ITEM; h.idx = FAV_IDX[k]; return h;
                }
            }
        } else if (st->page == PG_ME) {
            if (rect_hit(L_MX, L_MY, L_MW, 188, x, y)) { h.kind = HIT_LOGIN; return h; }
            for (int i = 0; i < 4; i++) {
                int c = i % 2, r = i / 2;
                if (rect_hit(L_MX + 390 + c * 386, L_MY + 206 + r * 176, 368, 158, x, y)) {
                    h.kind = HIT_ITEM; h.idx = i; return h;
                }
            }
        }
    } else {
        if (st->page == PG_RECO) {
            h.kind = HIT_ITEM; h.idx = st->sel; return h;
        } else if (st->page == PG_SECT) {
            for (int i = 0; i < 12; i++) {
                int c = i % 2, r = i / 2;
                if (rect_hit(P_MX + c * 341, P_TOP + 26 + r * 146, 321, 126, x, y)) { h.kind = HIT_CAT; h.idx = i; return h; }
            }
        } else if (st->page == PG_DYN) {
            for (int i = 0; i < 6; i++) {
                int yy = P_TOP + 26 + i * (port_dyn_card_h() + 20) - st->sy;
                if (rect_hit(P_MX, yy, P_CW, port_dyn_card_h(), x, y)) { h.kind = HIT_ITEM; h.idx = DYNS[i].vid; return h; }
            }
        } else if (st->page == PG_FAV) {
            for (int k = 0; k < 6; k++) {
                int c = k % 2, r = k / 2;
                if (rect_hit(P_MX + c * 341, P_TOP + 80 + r * 309, 321, 290, x, y)) {
                    h.kind = HIT_ITEM; h.idx = FAV_IDX[k]; return h;
                }
            }
        } else if (st->page == PG_ME) {
            if (rect_hit(P_MX, P_TOP + 26, P_CW, 308, x, y)) { h.kind = HIT_LOGIN; return h; }
            for (int i = 0; i < 5; i++)
                if (rect_hit(P_MX, P_TOP + 26 + 320 + i * 132, P_CW, 132, x, y)) { h.kind = HIT_ITEM; h.idx = i; return h; }
        }
    }
    return h;
}

/* ============================ 总入口 ============================ */

/* ---- 扫码登录弹窗 ---- */
static void login_dlg(const UiState *st)
{
    int vert = (st->mode == MODE_PORT);
    int SW = vert ? PW : SCR_W, SH = vert ? PH : SCR_H;
    int cw  = vert ? 560 : 480;
    int ch  = vert ? 640 : 480;
    int cx0 = (SW - cw) / 2, cy0 = (SH - ch) / 2;

    fill_rect(0, 0, SW, SH, RGBA(0, 0, 0, 0xC0));
    fill_round(cx0, cy0, cw, ch, 28, C_CARD);
    stroke_round(cx0, cy0, cw, ch, 28, 1, RGBA(0xFF, 0xFF, 0xFF, 0x14));

    int mid = cx0 + cw / 2;
    tbc(mid, cy0 + (vert ? 58 : 52), vert ? 26 : 24, TX, "扫码登录");
    tbc(mid, cy0 + (vert ? 98 : 88), 15, TX3, "用哔哩哔哩 App 扫一扫，安全快捷");

    int qs = vert ? 340 : 220;
    int qx = mid - qs / 2;
    int qy = cy0 + (vert ? 138 : 110);
    fill_round(qx, qy, qs, qs, 14, RGBA(0xFF, 0xFF, 0xFF, 0xFF));
    tbc(mid, qy + qs / 2, 15, RGBA(0x9A, 0x9F, 0xA5, 0xFF), "二维码待联网生成");

    tbc(mid, qy + qs + (vert ? 42 : 34), 14, TX3, "手机上确认即可登录");

    int bw = vert ? 240 : 200, bh = vert ? 60 : 56;
    int by = cy0 + ch - bh - (vert ? 36 : 28);
    fill_round(mid - bw / 2, by, bw, bh, bh / 2, C_CARD2);
    tbc(mid, by + bh / 2, 17, TX, "取消");
}

void ui_draw(UiState *st)
{
    Canvas cv;
    s_spin += 5.0f;
    if (s_spin >= 360.0f) s_spin -= 360.0f;
    if (st->mode == MODE_LAND) cv_begin(&cv, SCR_W, SCR_H);
    else                       cv_begin(&cv, PW, PH);

    if (st->mode == MODE_LAND) {
        cv_clear(C_BG);
        land_sidebar(st);
        land_topbar(st);
        if (st->page == PG_PLAY) {
            if (st->full) { land_play_full(st); }
            else { land_play(st); if (st->show_ctl) draw_bar(st); }
        } else if (st->page == PG_RECO) land_grid(st);
        else if (st->page == PG_SECT)  land_section(st);
        else if (st->page == PG_DYN)   land_dynamic(st);
        else if (st->page == PG_FAV)   land_fav(st);
        else if (st->page == PG_SET)   land_set(st);
        else if (st->page == PG_ABOUT) land_about(st);
        else                           land_me(st);
    } else {
        cv_clear(C_BLACK);
        if (st->page == PG_PLAY) {
            st->sy_max = 1400;
            if (st->sy < 0) st->sy = 0;
            if (st->sy > st->sy_max) st->sy = st->sy_max;
            port_play(st);
            if (st->show_ctl) draw_bar(st);
        } else if (st->page == PG_RECO) {
            fill_rect(0, 0, PW, PH, C_BG);
            port_feed(st);        /* 整屏单条：封面铺满 0..1280，跟 #v-feed{top:0} 一致 */
            port_topbar(st);      /* 顶栏是浮在信息流上的玻璃层，不占画面高度 */
            port_tabs(st);
        } else {
            fill_rect(0, 0, PW, PH, C_BG);
            if (st->page == PG_DYN) {
                int need = 26 + 6 * (port_dyn_card_h() + 20) + 10;
                st->sy_max = need - (PH - P_TAB - P_TOP);
                if (st->sy_max < 0) st->sy_max = 0;
                if (st->sy < 0) st->sy = 0;
                if (st->sy > st->sy_max) st->sy = st->sy_max;
            } else {
                st->sy_max = 0;
                st->sy = 0;
            }
            if (st->page == PG_SECT)      port_section(st);
            else if (st->page == PG_DYN)  port_dynamic(st);
            else if (st->page == PG_FAV)  port_fav(st);
            else if (st->page == PG_SET)  port_set(st);
            else if (st->page == PG_ABOUT)port_about(st);
            else                          port_me(st);
            port_topbar(st);
            if (st->page != PG_SET && st->page != PG_ABOUT) port_tabs(st);
        }
    }
    if (st->dlg == 1) login_dlg(st);
    if (st->debug) draw_debug(st);
}
