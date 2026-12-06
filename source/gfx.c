/* gfx.c —— 软件绘制实现 */
#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Canvas g_cv = {NULL, 0, 0, 0};

static u32 g_cv_buf[CV_MAX_W * CV_MAX_H];

void cv_begin(Canvas *c, int w, int h)
{
    c->px = g_cv_buf;
    c->w = w;
    c->h = h;
    c->stride = w;
    g_cv = *c;
}

void cv_clear(u32 color)
{
    int n = g_cv.w * g_cv.h;
    u32 *p = g_cv.px;
    for (int i = 0; i < n; i++) p[i] = color;
}

/* ---------- 基本图元 ---------- */

static inline void put(int x, int y, u32 c)
{
    if (x < 0 || y < 0 || x >= g_cv.w || y >= g_cv.h) return;
    g_cv.px[(size_t)y * g_cv.stride + x] = c;
}

static inline void blend(int x, int y, u32 c, int a)
{
    if (a <= 0) return;
    if (x < 0 || y < 0 || x >= g_cv.w || y >= g_cv.h) return;
    if (a >= 255) { g_cv.px[(size_t)y * g_cv.stride + x] = c; return; }
    u32 *d = &g_cv.px[(size_t)y * g_cv.stride + x];
    int dr = *d & 0xFF, dg = (*d >> 8) & 0xFF, db = (*d >> 16) & 0xFF, da = (*d >> 24) & 0xFF;
    int sr = c & 0xFF, sg = (c >> 8) & 0xFF, sb = (c >> 16) & 0xFF, sa = (c >> 24) & 0xFF;
    int ia = 255 - a;
    int rr = (sr * a + dr * ia) / 255;
    int gg = (sg * a + dg * ia) / 255;
    int bb = (sb * a + db * ia) / 255;
    int aa = sa + da * ia / 255;
    if (aa > 255) aa = 255;
    *d = (u32)rr | ((u32)gg << 8) | ((u32)bb << 16) | ((u32)aa << 24);
}

void fill_rect(int x, int y, int w, int h, u32 c)
{
    fill_rect_a(x, y, w, h, c, 255);
}

void fill_rect_a(int x, int y, int w, int h, u32 c, int alpha)
{
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w; if (x1 > g_cv.w) x1 = g_cv.w;
    int y1 = y + h; if (y1 > g_cv.h) y1 = g_cv.h;
    int a = alpha * (((c >> 24) & 0xFF)) / 255;
    for (int yy = y0; yy < y1; yy++) {
        u32 *row = g_cv.px + (size_t)yy * g_cv.stride;
        if (a >= 255) {
            for (int xx = x0; xx < x1; xx++) row[xx] = c | 0xFF000000;
        } else {
            for (int xx = x0; xx < x1; xx++) blend(xx, yy, c | 0xFF000000, a);
        }
    }
}

void fill_round(int x, int y, int w, int h, int r, u32 c)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { fill_rect(x, y, w, h, c); return; }
    fill_rect(x + r, y, w - 2 * r, h, c);
    fill_rect(x, y + r, r, h - 2 * r, c);
    fill_rect(x + w - r, y + r, r, h - 2 * r, c);
    /* 四角 */
    for (int dy = 0; dy < r; dy++) {
        for (int dx = 0; dx < r; dx++) {
            int ddx = r - dx - 1, ddy = r - dy - 1;
            if (ddx * ddx + ddy * ddy <= r * r) {
                put(x + dx, y + dy, c);
                put(x + w - 1 - dx, y + dy, c);
                put(x + dx, y + h - 1 - dy, c);
                put(x + w - 1 - dx, y + h - 1 - dy, c);
            }
        }
    }
}

static int inside_round(int px, int py, int x, int y, int w, int h, int r)
{
    if (px < x || py < y || px >= x + w || py >= y + h) return 0;
    if (r <= 0) return 1;
    int cx, cy;
    if (px < x + r) cx = x + r; else if (px >= x + w - r) cx = x + w - r - 1; else return 1;
    if (py < y + r) cy = y + r; else if (py >= y + h - r) cy = y + h - r - 1; else return 1;
    int dx = px - cx, dy = py - cy;
    return dx * dx + dy * dy <= r * r;
}

void stroke_round(int x, int y, int w, int h, int r, int t, u32 c)
{
    if (t < 1) t = 1;
    int r2 = r > 0 ? r : 0;
    int ir = r2 - t; if (ir < 0) ir = 0;
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            if (inside_round(xx, yy, x, y, w, h, r2) &&
                !inside_round(xx, yy, x + t, y + t, w - 2 * t, h - 2 * t, ir))
                put(xx, yy, c);
        }
    }
}

void fill_circle(int cx, int cy, int r, u32 c)
{
    for (int dy = -r; dy <= r; dy++) {
        int dyy = dy * dy;
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dyy <= r * r) dx++;
        for (int xx = cx - dx; xx <= cx + dx; xx++) put(xx, cy + dy, c);
    }
}

void stroke_circle(int cx, int cy, int r, int t, u32 c)
{
    int ri = r - t; if (ri < 0) ri = 0;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= r * r && d2 >= ri * ri) put(cx + dx, cy + dy, c);
        }
    }
}

void v_gradient(int x, int y, int w, int h, u32 top, u32 bottom)
{
    for (int i = 0; i < h; i++) {
        int t = h > 1 ? i * 255 / (h - 1) : 0;
        int r = ((top & 0xFF) * (255 - t) + (bottom & 0xFF) * t) / 255;
        int g = (((top >> 8) & 0xFF) * (255 - t) + ((bottom >> 8) & 0xFF) * t) / 255;
        int b = (((top >> 16) & 0xFF) * (255 - t) + ((bottom >> 16) & 0xFF) * t) / 255;
        fill_rect(x, y + i, w, 1, RGBA(r, g, b, 0xFF));
    }
}

/* ---------- 字体 ---------- */

#define GW 48
#define GH 52

typedef struct {
    u32 cp;
    u16 adv;
    u16 pad;
} GlyphRec;

static GlyphRec *g_rec = NULL;
static u8 *g_bmp = NULL;
static u32 g_count = 0;
static int g_cw = GW, g_ch = GH;

bool font_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char magic[4];
    u32 hdr[4] = {0};
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "FNT1", 4)) { fclose(f); return false; }
    if (fread(hdr, 4, 4, f) != 4) { fclose(f); return false; }
    g_count = hdr[0];
    g_cw = (int)hdr[1];
    g_ch = (int)hdr[2];
    u32 bmp_off = hdr[3];

    g_rec = (GlyphRec *)malloc((size_t)g_count * sizeof(GlyphRec));
    if (!g_rec) { fclose(f); return false; }
    if (fread(g_rec, sizeof(GlyphRec), g_count, f) != g_count) { fclose(f); return false; }

    size_t bmp_size = (size_t)g_count * g_cw * g_ch;
    g_bmp = (u8 *)malloc(bmp_size);
    if (!g_bmp) { fclose(f); return false; }
    fseek(f, (long)bmp_off, SEEK_SET);
    if (fread(g_bmp, 1, bmp_size, f) != bmp_size) { fclose(f); return false; }

    fclose(f);
    return true;
}

static const GlyphRec *find_glyph(u32 cp)
{
    int lo = 0, hi = (int)g_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (g_rec[mid].cp == cp) return &g_rec[mid];
        if (g_rec[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* 解 UTF-8，返回码点并推进指针 */
static u32 utf8_next(const char **sp)
{
    const unsigned char *s = (const unsigned char *)*sp;
    u32 cp;
    if (s[0] < 0x80) { cp = s[0]; *sp += 1; }
    else if ((s[0] & 0xE0) == 0xC0) { cp = ((u32)(s[0] & 0x1F) << 6) | (s[1] & 0x3F); *sp += 2; }
    else if ((s[0] & 0xF0) == 0xE0) { cp = ((u32)(s[0] & 0x0F) << 12) | ((u32)(s[1] & 0x3F) << 6) | (s[2] & 0x3F); *sp += 3; }
    else { cp = ((u32)(s[0] & 0x07) << 18) | ((u32)(s[1] & 0x3F) << 12) | ((u32)(s[2] & 0x3F) << 6) | (s[3] & 0x3F); *sp += 4; }
    return cp;
}

int text_h(int size)
{
    return size;
}

int text_w(const char *s, int size)
{
    int w = 0;
    while (*s) {
        u32 cp = utf8_next(&s);
        const GlyphRec *g = find_glyph(cp);
        if (!g) { w += size / 2; continue; }
        w += (int)((long)g->adv * size / GW);
    }
    return w;
}

static void draw_glyph(const GlyphRec *g, int idx, int x, int y, int size, u32 color)
{
    const u8 *src = g_bmp + (size_t)idx * g_cw * g_ch;
    int aw = g->adv > 0 ? (int)g->adv : g_cw;
    if (aw > g_cw) aw = g_cw;
    int tw = (int)((long)aw * size / GW);
    if (tw < 1) tw = 1;
    int th = (int)((long)g_ch * size / GW);
    if (th < 1) th = 1;
    int a0 = (color >> 24) & 0xFF;

    if (tw >= aw && th >= g_ch) {
        /* 放大：最近邻，保持边缘锐利 */
        for (int dy = 0; dy < th; dy++) {
            int sy = dy * g_ch / th;
            if (sy >= g_ch) sy = g_ch - 1;
            for (int dx = 0; dx < tw; dx++) {
                int sx = dx * aw / tw;
                if (sx >= aw) sx = aw - 1;
                int a = src[(size_t)sy * g_cw + sx] * a0 / 255;
                if (a > 4) blend(x + dx, y + dy, color | 0xFF000000, a);
            }
        }
        return;
    }

    /* 缩小：源像素按面积取平均，抗锯齿 */
    for (int dy = 0; dy < th; dy++) {
        int sy0 = dy * g_ch / th;
        int sy1 = (dy + 1) * g_ch / th;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > g_ch) sy1 = g_ch;
        for (int dx = 0; dx < tw; dx++) {
            int sx0 = dx * aw / tw;
            int sx1 = (dx + 1) * aw / tw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > aw) sx1 = aw;
            int sum = 0, n = 0;
            for (int sy = sy0; sy < sy1; sy++) {
                const u8 *row = src + (size_t)sy * g_cw;
                for (int sx = sx0; sx < sx1; sx++) { sum += row[sx]; n++; }
            }
            if (!n) continue;
            int v = sum / n;
            int a = v * a0 / 255;
            if (a > 2) blend(x + dx, y + dy, color | 0xFF000000, a);
        }
    }
}

void text(int x, int y, int size, u32 color, const char *s)
{
    int cx = x;
    while (*s) {
        u32 cp = utf8_next(&s);
        const GlyphRec *g = find_glyph(cp);
        if (!g) { cx += size / 2; continue; }
        int idx = (int)(g - g_rec);
        draw_glyph(g, idx, cx, y, size, color);
        cx += (int)((long)g->adv * size / GW);
    }
}

void text_center(int cx, int y, int size, u32 color, const char *s)
{
    text(cx - text_w(s, size) / 2, y, size, color, s);
}

void text_right(int rx, int y, int size, u32 color, const char *s)
{
    text(rx - text_w(s, size), y, size, color, s);
}

void text_clip(int x, int y, int size, u32 color, const char *s, int max_w)
{
    int cx = x;
    while (*s) {
        const char *save = s;
        u32 cp = utf8_next(&s);
        const GlyphRec *g = find_glyph(cp);
        int adv = g ? (int)((long)g->adv * size / GW) : size / 2;
        if (cx + adv > x + max_w) break;
        if (g) draw_glyph(g, (int)(g - g_rec), cx, y, size, color);
        cx += adv;
        (void)save;
    }
}

/* ---------- 输出 ---------- */

void present(Framebuffer *fb, bool rot90)
{
    u32 stride = 0;
    u8 *out = (u8 *)framebufferBegin(fb, &stride);
    if (!out) return;

    if (!rot90) {
        int w = g_cv.w, h = g_cv.h;
        for (int y = 0; y < h; y++)
            memcpy(out + (size_t)y * stride, g_cv.px + (size_t)y * g_cv.stride, (size_t)w * 4);
    } else {
        /* 画布 720×1280 顺时针旋转 90° 铺满 1280×720：dst(x,y) = src(y, 1280-1-x) */
        u32 *dst = (u32 *)out;
        for (int y = 0; y < 720; y++) {
            u32 *row = (u32 *)(out + (size_t)y * stride);
            for (int x = 0; x < 1280; x++) {
                int sx = y;
                int sy = 1280 - 1 - x;
                row[x] = g_cv.px[(size_t)sy * g_cv.stride + sx];
            }
        }
        (void)dst;
    }
    framebufferEnd(fb);
}
