/* gfx.h —— 软件绘制层：画布、矩形、圆角、圆、文字、图集字体 */
#pragma once
#include <switch.h>
#include <stdbool.h>
#include <stdint.h>

#define CV_MAX_W 1280
#define CV_MAX_H 1280

/* 颜色：0xAABBGGRR（framebuffer RGBA8 小端） */
#define RGBA(r, g, b, a) ((u32)(r) | ((u32)(g) << 8) | ((u32)(b) << 16) | ((u32)(a) << 24))
#define C_BG       RGBA(0x0B, 0x0C, 0x0E, 0xFF)
#define C_CARD     RGBA(0x17, 0x18, 0x1B, 0xFF)
#define C_CARD2    RGBA(0x22, 0x24, 0x2A, 0xFF)
#define C_LINE     RGBA(0xFF, 0xFF, 0xFF, 0x14)
#define C_TX       RGBA(0xF5, 0xF5, 0xF7, 0xFF)
#define C_TX2      RGBA(0x9A, 0xA0, 0xA6, 0xFF)
#define C_PINK     RGBA(0xFB, 0x72, 0x99, 0xFF)
#define C_BLACK    RGBA(0, 0, 0, 0xFF)

typedef struct { u32 *px; int w, h, stride; } Canvas;

extern Canvas g_cv;              /* 当前画布（逻辑分辨率） */
void cv_begin(Canvas *c, int w, int h);
void cv_clear(u32 color);

void fill_rect(int x, int y, int w, int h, u32 c);
void fill_rect_a(int x, int y, int w, int h, u32 c, int alpha); /* alpha 0-255 */
void fill_round(int x, int y, int w, int h, int r, u32 c);
void stroke_round(int x, int y, int w, int h, int r, int t, u32 c);
void fill_circle(int cx, int cy, int r, u32 c);
void stroke_circle(int cx, int cy, int r, int t, u32 c);
void v_gradient(int x, int y, int w, int h, u32 top, u32 bottom);
void put_px(int x, int y, u32 c);
void fill_tri(int x1, int y1, int x2, int y2, int x3, int y3, u32 c);
void round_mask(int x, int y, int w, int h, int r, u32 bg); /* 把圆角外的四角涂成 bg */
void path_stroke(int ox, int oy, float sc, float sw, u32 c, const float *p, int n, int closed);

/* 字体 */
bool font_load(const char *atlas_path); /* 优先系统共享字体，其次该点阵图集 */
const char *font_status(void);          /* sys0.. / file / atlas / none */
bool font_try_file(const char *path);   /* 调试：指定 ttf 当字体（发布不用） */
int  text_w(const char *s, int size);
int  text_mid(int size);        /* 按「中」字估的中线（旧） */
int  text_ink_mid(const char *s, int size);  /* 整串墨迹中线，精确 */
int  text_ink_cx(const char *s, int size);   /* 整串墨迹水平中心 */
int  text_h(int size);
void text(int x, int y, int size, u32 color, const char *s);          /* utf8 */
void text_center(int cx, int y, int size, u32 color, const char *s);
void text_right(int rx, int y, int size, u32 color, const char *s);
void text_clip(int x, int y, int size, u32 color, const char *s, int max_w);
int text_wrap(int x, int y, int size, u32 color, const char *s, int max_w, int max_lines, int line_h);

/* 输出到屏幕 */
void present(Framebuffer *fb, bool rot90);
