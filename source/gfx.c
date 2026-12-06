/* gfx.c —— 软件绘制实现 */
#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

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

/* 带 alpha 的落点：不透明直接写，半透明走混色（圆角/圆/三角都要用，否则半透明色块四角会变实） */
static inline void pix(int x, int y, u32 c)
{
    int a = (int)((c >> 24) & 0xFF);
    if (a >= 255) put(x, y, c);
    else if (a > 0) blend(x, y, c, a);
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

/* ---------- 抗锯齿：按覆盖率混合，边缘才不会有台阶 ---------- */

static inline int cov(double d)      /* d 为有符号距离（像素），>0 在形状外 */
{
    double a = 0.5 - d;
    if (a <= 0.0) return 0;
    if (a >= 1.0) return 255;
    return (int)(a * 255.0 + 0.5);
}

static inline void blend_cov(int x, int y, u32 c, int cv)
{
    if (cv <= 0) return;
    int sa = (int)((c >> 24) & 0xFF);
    int a = sa * cv / 255;
    if (a <= 0) return;
    blend(x, y, c, a);
}

void fill_round(int x, int y, int w, int h, int r, u32 c)
{
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { fill_rect(x, y, w, h, c); return; }

    double cx = x + w / 2.0, cy = y + h / 2.0;
    double bx = w / 2.0 - r, by = h / 2.0 - r;
    double ri = (r > 1) ? r - 1.0 : 0.0;
    double ro = r + 1.0;

    for (int py = y; py < y + h; py++) {
        double dy = fabs(py + 0.5 - cy) - by;
        double ay = dy > 0 ? dy : 0.0;
        for (int px = x; px < x + w; px++) {
            double dx = fabs(px + 0.5 - cx) - bx;
            if (dx <= 0 && dy <= 0) { blend_cov(px, py, c, 255); continue; }
            double ax = dx > 0 ? dx : 0.0;
            double d2 = ax * ax + ay * ay;
            if (d2 >= ro * ro) continue;
            if (d2 <= ri * ri) { blend_cov(px, py, c, 255); continue; }
            blend_cov(px, py, c, cov(sqrt(d2) - r));
        }
    }
}

void stroke_round(int x, int y, int w, int h, int r, int t, u32 c)
{
    if (w <= 0 || h <= 0) return;
    if (t < 1) t = 1;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r < 0) r = 0;

    double cx = x + w / 2.0, cy = y + h / 2.0;
    double bx = w / 2.0 - r, by = h / 2.0 - r;
    double ro = r + 1.0;

    for (int py = y - 1; py <= y + h; py++) {
        double dy = fabs(py + 0.5 - cy) - by;
        double ay = dy > 0 ? dy : 0.0;
        for (int px = x - 1; px <= x + w; px++) {
            double dx = fabs(px + 0.5 - cx) - bx;
            double ax = dx > 0 ? dx : 0.0;
            double d2 = ax * ax + ay * ay;
            double d = (d2 > 0) ? sqrt(d2) - r : -r;
            if (d > ro || d < -(double)t - 1.0) continue;
            int a_out = cov(d);
            int a_in = cov(d + t);
            blend_cov(px, py, c, a_out - a_in);
        }
    }
}

void fill_circle(int cx, int cy, int r, u32 c)
{
    if (r <= 0) return;
    double ri = (r > 1) ? r - 1.0 : 0.0, ro = r + 1.0;
    for (int py = cy - r - 1; py <= cy + r + 1; py++) {
        double dy = py + 0.5 - cy;
        for (int px = cx - r - 1; px <= cx + r + 1; px++) {
            double dx = px + 0.5 - cx;
            double d2 = dx * dx + dy * dy;
            if (d2 >= ro * ro) continue;
            if (d2 <= ri * ri) { blend_cov(px, py, c, 255); continue; }
            blend_cov(px, py, c, cov(sqrt(d2) - r));
        }
    }
}

void stroke_circle(int cx, int cy, int r, int t, u32 c)
{
    if (r <= 0) return;
    if (t < 1) t = 1;
    double half = t / 2.0;
    double ro = r + half + 1.0;
    for (int py = cy - (int)ro; py <= cy + (int)ro; py++) {
        double dy = py + 0.5 - cy;
        for (int px = cx - (int)ro; px <= cx + (int)ro; px++) {
            double dx = px + 0.5 - cx;
            double d2 = dx * dx + dy * dy;
            if (d2 > ro * ro) continue;
            double d = sqrt(d2) - r;
            double ad = d < 0 ? -d : d;
            if (ad > half + 1.0) continue;
            blend_cov(px, py, c, cov(ad - half));
        }
    }
}

void put_px(int x, int y, u32 c) { pix(x, y, c); }

/* 三角形：像素内 3×3 采样，取命中比例当覆盖率 */
void fill_tri(int x1, int y1, int x2, int y2, int x3, int y3, u32 c)
{
    int minx = x1 < x2 ? (x1 < x3 ? x1 : x3) : (x2 < x3 ? x2 : x3);
    int maxx = x1 > x2 ? (x1 > x3 ? x1 : x3) : (x2 > x3 ? x2 : x3);
    int miny = y1 < y2 ? (y1 < y3 ? y1 : y3) : (y2 < y3 ? y2 : y3);
    int maxy = y1 > y2 ? (y1 > y3 ? y1 : y3) : (y2 > y3 ? y2 : y3);
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > g_cv.w - 1) maxx = g_cv.w - 1;
    if (maxy > g_cv.h - 1) maxy = g_cv.h - 1;

    double ax = x1, ay = y1, bx = x2, by = y2, cx3 = x3, cy3 = y3;
    double area = (bx - ax) * (cy3 - ay) - (by - ay) * (cx3 - ax);
    if (area == 0.0) return;

    for (int py = miny; py <= maxy; py++) {
        for (int px = minx; px <= maxx; px++) {
            int hit = 0;
            for (int sy = 0; sy < 3; sy++) {
                for (int sx = 0; sx < 3; sx++) {
                    double tx = px + (sx + 0.5) / 3.0;
                    double ty = py + (sy + 0.5) / 3.0;
                    double w1 = ((bx - ax) * (ty - ay) - (by - ay) * (tx - ax)) / area;
                    double w2 = ((tx - ax) * (cy3 - ay) - (ty - ay) * (cx3 - ax)) / area;
                    if (w1 >= 0 && w2 >= 0 && w1 + w2 <= 1) hit++;
                }
            }
            if (hit) blend_cov(px, py, c, hit * 255 / 9);
        }
    }
}

/* 圆角外的四角涂成底色（同样按覆盖率，不然圆角边会发毛） */
void round_mask(int x, int y, int w, int h, int r, u32 bg)
{
    if (r <= 0 || w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    double cx = x + w / 2.0, cy = y + h / 2.0;
    double bx = w / 2.0 - r, by = h / 2.0 - r;
    double ro = r + 1.5;
    for (int py = y; py < y + h; py++) {
        if (py + 0.5 > cy - by && py + 0.5 < cy + by) continue;
        double dy = fabs(py + 0.5 - cy) - by;
        double ay = dy > 0 ? dy : 0.0;
        for (int px = x; px < x + w; px++) {
            double dx = fabs(px + 0.5 - cx) - bx;
            if (dx <= 0 && dy <= 0) continue;
            double ax = dx > 0 ? dx : 0.0;
            /* 圆外很远的像素必须整块涂成背景色；原来这里 continue 会漏掉，
               只在圆边 1.5px 的一圈被抹黑，外侧仍留着卡片的方角 */
            if (ax * ax + ay * ay >= ro * ro) { blend_cov(px, py, bg, 255); continue; }
            /* 4×4 超采样求覆盖率，1px 内平滑过渡，圆角不会出现硬阶梯 */
            int hit = 0;
            for (int sy = 0; sy < 4; sy++) {
                for (int sx = 0; sx < 4; sx++) {
                    double sxp = px + (sx + 0.5) / 4.0, syp = py + (sy + 0.5) / 4.0;
                    double ddx = fabs(sxp - cx) - bx, ddy = fabs(syp - cy) - by;
                    double aax = ddx > 0 ? ddx : 0.0, aay = ddy > 0 ? ddy : 0.0;
                    if (aax * aax + aay * aay <= (double)r * r) hit++;
                }
            }
            int a = hit * 255 / 16;
            if (a < 255) blend_cov(px, py, bg, 255 - a);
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

/* ---------- 字体 ---------- * 主路径：系统共享字体（plGetSharedFontByType）+ stb_truetype 运行时栅格化，
 *         任意字号都按目标像素尺寸渲一次，灰阶抗锯齿，不是放大的点阵。
 * 兜底路径：romfs:/font.bin（旧的预烘点阵图集），系统字体拿不到时仍然能出字。
 */

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"
#include <switch/services/pl.h>

/* ===== A. 预烘点阵（兜底） ===== */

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

static bool atlas_load(const char *path)
{
    if (!path) return false;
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

static const GlyphRec *atlas_find(u32 cp)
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

static void atlas_glyph(const GlyphRec *g, int idx, int x, int y, int size, u32 color)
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
            int sum = 0, n = 0, mx = 0;
            for (int sy = sy0; sy < sy1; sy++) {
                const u8 *row = src + (size_t)sy * g_cw;
                for (int sx = sx0; sx < sx1; sx++) {
                    int t = row[sx];
                    sum += t; n++;
                    if (t > mx) mx = t;
                }
            }
            if (!n) continue;
            /* 平均值让笔画在缩小时变灰，「一」这种单横会整条消失；
               取平均值和峰值的中间值，笔画才留得住，又不会糊成一团 */
            int v = (mx * 3 + sum / n) / 4;
            int a = v * a0 / 255;
            if (a > 2) blend(x + dx, y + dy, color | 0xFF000000, a);
        }
    }
}

/* ===== B. 系统字体 + stb_truetype ===== */

typedef struct {
    u32 cp;
    int size;
    int adv;                    /* 26.6 定点，单位 1/64 像素 */
    short bw, bh, xoff, yoff;
    unsigned char *bmp;
    u8 used;
} GCache;

#define GC_N          1024
#define GC_BYTES_MAX  (6u * 1024u * 1024u)

static GCache s_gc[GC_N];
static u32 s_gc_used = 0;
static stbtt_fontinfo s_fi;
static bool s_fi_ok = false;
static int s_size_cur = 0;
static float s_scale = 1.0f;

static const unsigned char *s_face_data = NULL;
static int s_face_len = 0;
static PlFontData s_pl_font;
static bool s_pl_ok = false;
static char s_font_msg[48] = "none";
static bool s_ttf_ok = false;

static void gc_wipe(void)
{
    for (int i = 0; i < GC_N; i++) {
        if (s_gc[i].bmp) { free(s_gc[i].bmp); s_gc[i].bmp = NULL; }
        s_gc[i].used = 0;
        s_gc[i].cp = 0;
        s_gc[i].size = 0;
    }
    s_gc_used = 0;
}

/* 在字体集合（TTC/OTF）里挑一个真的含中文音形的字面 */
static int face_pick(const unsigned char *data)
{
    int n = stbtt_GetNumberOfFonts(data);
    if (n <= 0) n = 1;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < n; i++) {
            int off = stbtt_GetFontOffsetForIndex(data, i);
            if (off < 0) continue;
            stbtt_fontinfo fi;
            if (!stbtt_InitFont(&fi, data, off)) continue;
            if (pass == 0) {
                if (stbtt_FindGlyphIndex(&fi, 0x4E2D)) { s_fi = fi; return i; }   /* 中 */
            } else {
                if (stbtt_FindGlyphIndex(&fi, 'A')) { s_fi = fi; return i; }
            }
        }
    }
    return -1;
}

/* size 就是“字身大小”：1em = size 像素，跟预烘点阵时代的字面观感一致 */
static void scale_for(int size)
{
    if (size == s_size_cur && s_size_cur != 0) return;
    s_size_cur = size;
    s_scale = stbtt_ScaleForMappingEmToPixels(&s_fi, (float)size);
}

/* 基线位置：让汉字字身（约 0.88em）落在 [y, y+size] 里，拉丁字母略微居中偏下 */
static int baseline_for(int size)
{
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(&s_fi, &asc, &desc, &gap);
    float off = 0.88f;
    if (asc > 0 && desc < 0) {
        float em = (float)(asc - desc);
        float fa = (float)asc / em;            /* 常用字体约 0.75 ~ 0.80 */
        off = fa * 1.14f;                       /* 抬到 0.86 ~ 0.92，兼顾汉字与拉丁 */
        if (off < 0.80f) off = 0.80f;
        if (off > 0.94f) off = 0.94f;
    }
    int b = (int)((float)size * off + 0.5f);
    if (b < 1) b = size;
    return b;
}

static const GCache *glyph_get(u32 cp, int size)
{
    if (!s_fi_ok) return NULL;
    u32 h = cp * 2654435761u ^ (u32)size * 2246822519u;
    GCache *e = &s_gc[h % GC_N];
    if (e->used && e->cp == cp && e->size == size) return e;
    if (e->bmp) { s_gc_used -= (u32)(e->bw * e->bh); free(e->bmp); e->bmp = NULL; }

    /* 小字号按 2 倍超采样再降采样，避免细笔画发虚 */
    int ss = (size <= 20) ? 2 : 1;
    scale_for(size * ss);
    int adv = size / 2, lsb = 0;
    stbtt_GetCodepointHMetrics(&s_fi, cp, &adv, &lsb);
    int bw = 0, bh = 0, xo = 0, yo = 0;
    unsigned char *bmp = stbtt_GetCodepointBitmap(&s_fi, 0, s_scale, (int)cp, &bw, &bh, &xo, &yo);

    if (bmp && ss > 1 && bw > 0 && bh > 0) {
        int w2 = bw / ss, h2 = bh / ss;
        unsigned char *small = (unsigned char *)malloc((size_t)(w2 * h2 > 0 ? w2 * h2 : 1));
        if (small) {
            for (int y2 = 0; y2 < h2; y2++) {
                for (int x2 = 0; x2 < w2; x2++) {
                    int sum = 0, n = 0;
                    for (int dy2 = 0; dy2 < ss; dy2++) {
                        const unsigned char *row = bmp + (size_t)(y2 * ss + dy2) * bw;
                        for (int dx2 = 0; dx2 < ss; dx2++) { sum += row[x2 * ss + dx2]; n++; }
                    }
                    small[y2 * w2 + x2] = (unsigned char)(n ? sum / n : 0);
                }
            }
            stbtt_FreeBitmap(bmp, NULL);
            bmp = small;
            bw = w2;
            bh = h2;
            xo = xo / ss;
            yo = yo / ss;
        } else {
            ss = 1;
        }
    }

    if ((u32)(bw * bh) > GC_BYTES_MAX) { if (bmp) free(bmp); return NULL; }
    if (s_gc_used + (u32)(bw * bh) > GC_BYTES_MAX) gc_wipe();

    e->cp = cp;
    e->size = size;
    e->adv = (int)((float)adv * s_scale * 64.0f / (float)ss + 0.5f);
    e->bw = (short)bw;
    e->bh = (short)bh;
    e->xoff = (short)xo;
    e->yoff = (short)yo;
    e->bmp = bmp;
    e->used = 1;
    s_gc_used += (u32)(bw * bh);
    return e;
}

static void ttf_glyph(int x, int y, const GCache *g, u32 color, int a0)
{
    if (!g->bmp || g->bw <= 0 || g->bh <= 0) return;
    if (x + g->bw <= 0 || x >= g_cv.w || y + g->bh <= 0 || y >= g_cv.h) return;
    for (int row = 0; row < g->bh; row++) {
        int dy = y + row;
        if (dy < 0 || dy >= g_cv.h) continue;
        const unsigned char *src = g->bmp + (size_t)row * g->bw;
        for (int col = 0; col < g->bw; col++) {
            int dx = x + col;
            if (dx < 0 || dx >= g_cv.w) continue;
            int a = src[col] * a0 / 255;
            if (a > 2) blend(dx, dy, color | 0xFF000000, a);
        }
    }
}

bool font_load(const char *atlas_path)
{
    gc_wipe();
    s_fi_ok = false;
    s_ttf_ok = false;
    memset(&s_fi, 0, sizeof(s_fi));
    snprintf(s_font_msg, sizeof(s_font_msg), "none");

    /* 1) 系统共享字体 */
    if (!s_pl_ok) s_pl_ok = R_SUCCEEDED(plInitialize(PlServiceType_User));
    if (s_pl_ok) {
        static const PlSharedFontType order[] = {
            PlSharedFontType_ChineseSimplified,
            PlSharedFontType_ExtChineseSimplified,
            PlSharedFontType_ChineseTraditional,
            PlSharedFontType_Standard,
        };
        for (unsigned i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
            if (R_FAILED(plGetSharedFontByType(&s_pl_font, order[i]))) continue;
            const unsigned char *d = (const unsigned char *)s_pl_font.address;
            int idx = face_pick(d);
            if (idx < 0) continue;
            s_face_data = d;
            s_face_len = (int)s_pl_font.size;
            s_fi_ok = true;
            s_ttf_ok = true;
            snprintf(s_font_msg, sizeof(s_font_msg), "sys%d", (int)order[i]);
            break;
        }
    }

    /* 2) 内存卡兜底 ttf */
    if (!s_ttf_ok) {
        static const char *paths[] = { "sdmc:/switch/bilipocket/font.ttf", "romfs:/font.ttf" };
        for (int p = 0; p < 2 && !s_ttf_ok; p++) {
            FILE *f = fopen(paths[p], "rb");
            if (!f) continue;
            fseek(f, 0, SEEK_END);
            long n = ftell(f);
            fseek(f, 0, SEEK_SET);
            unsigned char *buf = (n > 0) ? (unsigned char *)malloc((size_t)n) : NULL;
            if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
            fclose(f);
            if (!buf) continue;
            int idx = face_pick(buf);
            if (idx < 0) { free(buf); continue; }
            s_face_data = buf;
            s_face_len = (int)n;
            s_fi_ok = true;
            s_ttf_ok = true;
            snprintf(s_font_msg, sizeof(s_font_msg), "file");
        }
    }
    (void)s_face_data;
    (void)s_face_len;

    /* 3) 预烘点阵兜底 */
    bool atlas_ok = atlas_load(atlas_path);
    if (s_ttf_ok) return true;
    if (atlas_ok) { snprintf(s_font_msg, sizeof(s_font_msg), "atlas"); return true; }
    return false;
}

/* 预览/调试专用：指定一个 ttf 强制当字体用（发布版不用） */
bool font_try_file(const char *path)
{
    if (s_ttf_ok) return true;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = (n > 0) ? (unsigned char *)malloc((size_t)n) : NULL;
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
    fclose(f);
    if (!buf) return false;
    int idx = face_pick(buf);
    if (idx < 0) { free(buf); return false; }
    gc_wipe();
    s_face_data = buf;
    s_face_len = (int)n;
    s_fi_ok = true;
    s_ttf_ok = true;
    snprintf(s_font_msg, sizeof(s_font_msg), "file");
    return true;
}

const char *font_status(void)
{
    return s_font_msg;
}

int text_h(int size)
{
    return size;
}

int text_w(const char *s, int size)
{
    if (!s) return 0;
    if (size < 6) size = 6;
    if (s_fi_ok) {
        int pen = 0;
        while (*s) {
            u32 cp = utf8_next(&s);
            const GCache *g = glyph_get(cp, size);
            if (g) pen += g->adv;
            else pen += size / 2 * 64;
        }
        return (pen + 32) >> 6;
    }
    int w = 0;
    while (*s) {
        u32 cp = utf8_next(&s);
        const GlyphRec *g = atlas_find(cp);
        if (!g) { w += size / 2; continue; }
        w += (int)((long)g->adv * size / GW);
    }
    return w;
}

void text(int x, int y, int size, u32 color, const char *s)
{
    if (!s) return;
    if (size < 6) size = 6;
    int a0 = (color >> 24) & 0xFF;

    if (s_fi_ok) {
        int base = y + baseline_for(size);
        int pen = 0;
        while (*s) {
            u32 cp = utf8_next(&s);
            if (cp == '\r') continue;
            const GCache *g = glyph_get(cp, size);
            if (!g) { pen += (size / 2) * 64; continue; }
            ttf_glyph(x + (pen >> 6) + g->xoff, base + g->yoff, g, color, a0);
            pen += g->adv;
        }
        return;
    }

    int cx = x;
    while (*s) {
        u32 cp = utf8_next(&s);
        const GlyphRec *g = atlas_find(cp);
        if (!g) { cx += size / 2; continue; }
        atlas_glyph(g, (int)(g - g_rec), cx, y, size, color);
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
    if (size < 6) size = 6;
    int cx = x;
    while (*s) {
        const char *save = s;
        u32 cp = utf8_next(&s);
        int adv;
        const GlyphRec *ag = NULL;
        const GCache *tg = NULL;
        if (s_fi_ok) {
            tg = glyph_get(cp, size);
            adv = tg ? (tg->adv >> 6) : size / 2;
        } else {
            ag = atlas_find(cp);
            adv = ag ? (int)((long)ag->adv * size / GW) : size / 2;
        }
        if (cx + adv > x + max_w) { s = save; break; }
        if (tg) {
            int base = y + baseline_for(size);
            ttf_glyph(cx + tg->xoff, base + tg->yoff, tg, color, (color >> 24) & 0xFF);
        } else if (ag) {
            atlas_glyph(ag, (int)(ag - g_rec), cx, y, size, color);
        }
        cx += adv;
    }
}

/* 自动换行：最多 max_lines 行，超出部分最后一行用「…」收尾。返回实际行数 */
int text_wrap(int x, int y, int size, u32 color, const char *s, int max_w, int max_lines, int line_h)
{
    if (!s || !*s || max_lines <= 0) return 0;
    const char *p = s;
    int line = 0;
    while (*p && line < max_lines) {
        char buf[248];
        int bl = 0, cut = 0;
        const char *q = p, *last = p;
        buf[0] = 0;
        while (*q) {
            const char *save = q;
            u32 cp = utf8_next(&q);
            char tmp[8];
            int tn = 0;
            if (cp < 0x80) tmp[tn++] = (char)cp;
            else if (cp < 0x800) { tmp[tn++] = (char)(0xC0 | (cp >> 6)); tmp[tn++] = (char)(0x80 | (cp & 0x3F)); }
            else if (cp < 0x10000) {
                tmp[tn++] = (char)(0xE0 | (cp >> 12));
                tmp[tn++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                tmp[tn++] = (char)(0x80 | (cp & 0x3F));
            } else {
                tmp[tn++] = (char)(0xF0 | (cp >> 18));
                tmp[tn++] = (char)(0x80 | ((cp >> 12) & 0x3F));
                tmp[tn++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                tmp[tn++] = (char)(0x80 | (cp & 0x3F));
            }
            if (bl + tn + 1 >= (int)sizeof(buf)) { cut = 1; q = save; break; }
            memcpy(buf + bl, tmp, (size_t)tn);
            bl += tn;
            buf[bl] = 0;
            if (text_w(buf, size) > max_w) { bl -= tn; buf[bl] = 0; q = save; cut = 1; break; }
            last = q;
        }
        if (bl == 0) break;
        if (cut && line == max_lines - 1) {
            /* 末尾换成「…」，腾出三个像素宽 */
            int ew = text_w("…", size);
            while (bl > 0 && text_w(buf, size) + ew > max_w) {
                bl--;
                while (bl > 0 && ((unsigned char)buf[bl] & 0xC0) == 0x80) bl--;
                buf[bl] = 0;
            }
            strncat(buf, "…", sizeof(buf) - strlen(buf) - 1);
        }
        text(x, y + line * line_h, size, color, buf);
        p = last;
        line++;
        if (!cut) break;
    }
    return line;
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

/* 折线描边：pts 是 24 单位 viewBox 里的 (x,y) 对，sc = 目标边长/24 */
void path_stroke(int ox, int oy, float sc, float sw, u32 c, const float *p, int n, int closed)
{
    if (n < 2) return;
    float hw = sw * 0.5f;
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (int i = 0; i < n; i++) {
        float X = ox + p[i * 2] * sc, Y = oy + p[i * 2 + 1] * sc;
        if (X < minx) minx = X;
        if (X > maxx) maxx = X;
        if (Y < miny) miny = Y;
        if (Y > maxy) maxy = Y;
    }
    int x0 = (int)(minx - hw) - 1, x1 = (int)(maxx + hw) + 2;
    int y0 = (int)(miny - hw) - 1, y1 = (int)(maxy + hw) + 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > g_cv.w) x1 = g_cv.w;
    if (y1 > g_cv.h) y1 = g_cv.h;
    int segs = closed ? n : n - 1;
    for (int py = y0; py < y1; py++) {
        float fy = (float)py + 0.5f;
        for (int px = x0; px < x1; px++) {
            float fx = (float)px + 0.5f, best = 1e9f;
            for (int s = 0; s < segs; s++) {
                int a = s % n, b = (s + 1) % n;
                float ax = ox + p[a * 2] * sc, ay = oy + p[a * 2 + 1] * sc;
                float bx = ox + p[b * 2] * sc, by = oy + p[b * 2 + 1] * sc;
                float vx = bx - ax, vy = by - ay, wx = fx - ax, wy = fy - ay;
                float L = vx * vx + vy * vy;
                float t = (L > 0.0001f) ? (wx * vx + wy * vy) / L : 0.0f;
                if (t < 0) t = 0;
                if (t > 1) t = 1;
                float dx = wx - vx * t, dy = wy - vy * t;
                float d = sqrtf(dx * dx + dy * dy);
                if (d < best) best = d;
            }
            blend_cov(px, py, c, cov(best - hw));
        }
    }
}

/* 整串文字的墨迹中线：给定 cy，text() 要传 y = cy - text_ink_mid(s,size)。
   不再用 em 比例或 ascent/descent 推算——直接扫这串字里每个字形的 yoff..yoff+bh，
   得到真正会被画出来的像素上下边界。换任何字体、任何字号都精确居中。 */
int text_ink_mid(const char *s, int size)
{
    if (size < 6) size = 6;
    if (!s_fi_ok) return size * 52 / 100;
    int b = baseline_for(size);
    int top = 1 << 20, bot = -(1 << 20);
    const char *p = s;
    while (*p) {
        u32 cp = utf8_next(&p);
        if (cp == '\r' || cp == ' ' || cp == '\n') continue;
        const GCache *g = glyph_get(cp, size);
        if (!g || g->bh <= 0) continue;
        int y0 = b + g->yoff, y1 = y0 + g->bh;
        if (y0 < top) top = y0;
        if (y1 > bot) bot = y1;
    }
    if (top > bot) return b;
    return (top + bot) / 2;
}

/* 整串文字的墨迹水平中心（相对 text() 的 x 偏移）——左右也按真实墨迹对齐 */
int text_ink_cx(const char *s, int size)
{
    if (size < 6) size = 6;
    if (!s_fi_ok) return text_w(s, size) / 2;
    int pen = 0, left = 1 << 20, right = -(1 << 20);
    const char *p = s;
    while (*p) {
        u32 cp = utf8_next(&p);
        if (cp == '\r' || cp == '\n') continue;
        const GCache *g = glyph_get(cp, size);
        if (!g) { pen += (size / 2) * 64; continue; }
        if (g->bw > 0) {
            int gx = (pen >> 6) + g->xoff;
            if (gx < left) left = gx;
            if (gx + g->bw > right) right = gx + g->bw;
        }
        pen += g->adv;
    }
    if (left > right) return text_w(s, size) / 2;
    return (left + right) / 2;
}

/* 兼容旧调用：按「中」字估 */
int text_mid(int size)
{
    return text_ink_mid("\xE4\xB8\xAD", size);
}
