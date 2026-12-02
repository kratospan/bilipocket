/*
 * Switch Demo —— libnx 原生 homebrew 小 demo
 *
 * 功能：
 *   - 1280x720 帧缓冲全屏绘制（无 SDL、无引擎，纯 libnx）
 *   - 一个会弹跳的霓虹方块，带拖尾
 *   - 右下角四个按钮指示灯，实时显示 A / B / X / Y 状态
 *   - 摇杆可以推方块
 *
 * 按键：
 *   摇杆 / 十字键   推方块
 *   A               加速（速度 x1.2）
 *   B               减速（速度 x0.8）
 *   X               复位
 *   Y               反转方向
 *   +               退出
 *
 * 编译：devkitPro + libnx，make 出 switch-demo.nro
 */

#include <switch.h>
#include <math.h>

#define SCREEN_W 1280
#define SCREEN_H 720

#define RGBA8(r, g, b, a) ((u32)(r) | ((u32)(g) << 8) | ((u32)(b) << 16) | ((u32)(a) << 24))

typedef struct {
    float x, y;
    float vx, vy;
} Ball;

static void fill_rect(u8 *base, u32 stride, int x, int y, int w, int h, u32 color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;

    for (int yy = y; yy < y + h; yy++) {
        u32 *row = (u32 *)(base + (u32)yy * stride);
        for (int xx = x; xx < x + w; xx++) {
            row[xx] = color;
        }
    }
}

/* 实心圆，用逐行描边的办法画，避免开方 */
static void fill_circle(u8 *base, u32 stride, int cx, int cy, int r, u32 color)
{
    for (int dy = -r; dy <= r; dy++) {
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        int py = cy + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        u32 *row = (u32 *)(base + (u32)py * stride);
        int x0 = cx - dx;
        int x1 = cx + dx;
        if (x0 < 0) x0 = 0;
        if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
        for (int xx = x0; xx <= x1; xx++) row[xx] = color;
    }
}

static u32 hsv_to_rgb(float h, float s, float v, u8 a)
{
    float r = 0, g = 0, b = 0;
    int i = (int)(h * 6.0f) % 6;
    float f = h * 6.0f - (float)(int)(h * 6.0f);
    float p = v * (1.0f - s);
    float q = v * (1.0f - f * s);
    float t = v * (1.0f - (1.0f - f) * s);
    switch (i) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return RGBA8((u8)(r * 255.0f), (u8)(g * 255.0f), (u8)(b * 255.0f), a);
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    NWindow *win = nwindowGetDefault();
    Framebuffer fb;
    framebufferCreate(&fb, win, SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    Ball ball = { SCREEN_W / 2.0f, SCREEN_H / 2.0f, 5.0f, 3.4f };
    const float radius = 42.0f;
    float hue = 0.0f;
    bool inverted = false;

    /* 拖尾环形缓冲 */
    enum { TRAIL = 14 };
    float trail[TRAIL][2];
    int trail_head = 0;
    int trail_count = 0;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad);
        u64 held = padGetButtons(&pad);

        if (down & HidNpadButton_Plus) break;
        if (down & HidNpadButton_A) { ball.vx *= 1.2f; ball.vy *= 1.2f; }
        if (down & HidNpadButton_B) { ball.vx *= 0.8f; ball.vy *= 0.8f; }
        if (down & HidNpadButton_X) {
            ball.x = SCREEN_W / 2.0f; ball.y = SCREEN_H / 2.0f;
            ball.vx = 5.0f; ball.vy = 3.4f; inverted = false;
        }
        if (down & HidNpadButton_Y) inverted = !inverted;

        /* 摇杆推力 */
        HidAnalogStickState ls = padGetStickPos(&pad, 0);
        float ax = (float)ls.x / 32767.0f;
        float ay = (float)ls.y / 32767.0f;
        if (fabsf(ax) > 0.2f) ball.vx += ax * 0.35f;
        if (fabsf(ay) > 0.2f) ball.vy -= ay * 0.35f;

        /* 限速，别飞到天外 */
        float sp = sqrtf(ball.vx * ball.vx + ball.vy * ball.vy);
        if (sp > 22.0f) { ball.vx *= 22.0f / sp; ball.vy *= 22.0f / sp; }
        if (sp < 0.6f) { ball.vx = 0.6f; ball.vy = 0.6f; }

        ball.x += inverted ? -ball.vx : ball.vx;
        ball.y += inverted ? -ball.vy : ball.vy;

        /* 碰边反弹 */
        if (ball.x - radius < 0) { ball.x = radius; ball.vx = -ball.vx; }
        if (ball.x + radius > SCREEN_W) { ball.x = SCREEN_W - radius; ball.vx = -ball.vx; }
        if (ball.y - radius < 0) { ball.y = radius; ball.vy = -ball.vy; }
        if (ball.y + radius > SCREEN_H) { ball.y = SCREEN_H - radius; ball.vy = -ball.vy; }

        trail[trail_head][0] = ball.x;
        trail[trail_head][1] = ball.y;
        trail_head = (trail_head + 1) % TRAIL;
        if (trail_count < TRAIL) trail_count++;

        hue += 0.004f;
        if (hue > 1.0f) hue -= 1.0f;

        u32 stride = 0;
        u8 *base = framebufferBegin(&fb, &stride);

        /* 背景：竖向渐变 */
        for (int y = 0; y < SCREEN_H; y++) {
            float t = (float)y / (float)SCREEN_H;
            u8 r = (u8)(10 + 18 * t);
            u8 g = (u8)(14 + 24 * t);
            u8 b = (u8)(34 + 40 * t);
            u32 c = RGBA8(r, g, b, 255);
            u32 *row = (u32 *)(base + (u32)y * stride);
            for (int x = 0; x < SCREEN_W; x++) row[x] = c;
        }

        /* 拖尾 */
        for (int i = 0; i < trail_count; i++) {
            int idx = (trail_head - 1 - i + TRAIL * 2) % TRAIL;
            float fade = 1.0f - (float)i / (float)TRAIL;
            int rr = (int)(radius * 0.85f * fade);
            if (rr <= 0) continue;
            u32 c = hsv_to_rgb(hue, 0.55f, 0.45f * fade, (u8)(90 * fade));
            fill_circle(base, stride, (int)trail[idx][0], (int)trail[idx][1], rr, c);
        }

        /* 主体 */
        fill_circle(base, stride, (int)ball.x, (int)ball.y, (int)radius,
                    hsv_to_rgb(hue, 0.85f, 1.0f, 255));

        /* 右下角按钮指示灯 */
        struct { u64 mask; int dx; int dy; float h; } lights[4] = {
            { HidNpadButton_A, 0,   0,  0.33f },
            { HidNpadButton_B, -86, 0,  0.02f },
            { HidNpadButton_X, 0,  -86, 0.58f },
            { HidNpadButton_Y, 86,  0,  0.80f },
        };
        int ox = SCREEN_W - 190;
        int oy = SCREEN_H - 110;
        for (int i = 0; i < 4; i++) {
            bool on = (held & lights[i].mask) != 0;
            int cx = ox + lights[i].dx;
            int cy = oy + lights[i].dy;
            fill_circle(base, stride, cx, cy, on ? 30 : 26,
                        on ? hsv_to_rgb(lights[i].h, 0.9f, 1.0f, 255)
                           : RGBA8(255, 255, 255, 40));
        }

        framebufferEnd(&fb);
    }

    framebufferClose(&fb);
    return 0;
}
