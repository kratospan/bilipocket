/* preview.c —— 只在电脑上用的离屏渲染，把每个页面导出成 BMP 以便肉眼检查。
 * 不参与 Switch 构建（在 tools/ 下，Makefile 只编 source/）。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "player.h"
#include <switch/services/pl.h>
#include "ui.h"

Player g_pl;
char g_pl_err[160] = "";

/* ui.c / main.c 会引用的玩家接口，这里给最简实现 */
bool player_open(const char *p, int dx, int dy, int dw, int dh)
{ (void)p;(void)dx;(void)dy;(void)dw;(void)dh; return false; }
bool player_relayout(int dx,int dy,int dw,int dh){(void)dx;(void)dy;(void)dw;(void)dh;return false;}
void player_step(void) {}
void player_close(void) {}
void player_toggle(void) {}
void player_seek_rel(double s) { (void)s; }
void player_seek_abs(double s) { (void)s; }
int  player_frames(void) { return 0; }
bool player_has_frame(void) { return false; }
void player_blit(void) {}
const char *player_audio_status(void) { return "ok"; }

/* libnx 的 pl 服务在电脑上不存在，给空实现，字体走 romfs 点阵兜底 */
Result plInitialize(PlServiceType t) { (void)t; return 1; }
void plExit(void) {}
Result plGetSharedFontByType(PlFontData *d, PlSharedFontType t) { (void)d;(void)t; return 1; }

static void write_bmp(const char *fn, int w, int h)
{
    int row = (w * 4 + 3) & ~3;
    int data = row * h;
    unsigned char hdr[54] = { 0 };
    hdr[0] = 'B'; hdr[1] = 'M';
    int total = 54 + data;
    memcpy(hdr + 2, &total, 4);
    int off = 54; memcpy(hdr + 10, &off, 4);
    int ih = 40; memcpy(hdr + 14, &ih, 4);
    memcpy(hdr + 18, &w, 4);
    memcpy(hdr + 22, &h, 4);
    short one = 1; memcpy(hdr + 26, &one, 2);
    short bpp = 32; memcpy(hdr + 28, &bpp, 2);
    memcpy(hdr + 34, &data, 4);

    FILE *f = fopen(fn, "wb");
    fwrite(hdr, 1, 54, f);
    unsigned char *line = calloc(1, (size_t)row);
    for (int y = h - 1; y >= 0; y--) {
        u32 *src = g_cv.px + (size_t)y * g_cv.stride;
        for (int x = 0; x < w; x++) {
            u32 c = src[x];
            /* 0xAABBGGRR：低位是 R，BMP 里先放 B */
            int a = (int)((c >> 24) & 0xFF);
            int bb = (int)((c >> 16) & 0xFF) * a / 255;
            int gg = (int)((c >> 8) & 0xFF) * a / 255;
            int rr = (int)(c & 0xFF) * a / 255;
            line[x * 4 + 0] = (unsigned char)bb; /* B */
            line[x * 4 + 1] = (unsigned char)gg; /* G */
            line[x * 4 + 2] = (unsigned char)rr; /* R */
            line[x * 4 + 3] = 0xFF;
        }
        fwrite(line, 1, (size_t)row, f);
    }
    free(line);
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "/tmp/prev";
    if (!font_load("romfs/font.bin")) { printf("font fail\n"); return 1; }
    font_try_file("/tmp/prev/cn.ttf");
    printf("font: %s\n", font_status());

    memset(&g_pl, 0, sizeof(g_pl));
    g_pl.volume = 0.7f;

    for (int mode = 0; mode < 2; mode++) {
        for (int page = 0; page <= 5; page++) {
            UiState st;
            memset(&st, 0, sizeof(st));
            st.mode = (mode == 0) ? MODE_LAND : MODE_PORT;
            st.page = (Page)page;
            st.prev = PG_RECO;
            st.nav = (page > 4) ? 0 : page;
            st.sel = 1;
            st.vid = 0;
            st.cat = 1;
            st.show_ctl = true;
            g_pl.open = false;
            if (page == 5) {
                g_pl.open = true;
                g_pl.playing = true;
                g_pl.dur = 8.0;
                g_pl.pos = 2.4;
                g_pl.vw = 640; g_pl.vh = 360;
                g_pl.dx = (mode == 0) ? 112 : 0;
                g_pl.dy = (mode == 0) ? 108 : 0;
                g_pl.dw = (mode == 0) ? 800 : PW;
                g_pl.dh = (mode == 0) ? 450 : 405;
            }

            Canvas c;
            cv_begin(&c, (mode == 0) ? SCR_W : PW, (mode == 0) ? SCR_H : PH);
            ui_draw(&st);

            char fn[256];
            snprintf(fn, sizeof(fn), "%s/%s_%d.bmp", dir, mode == 0 ? "land" : "port", page);
            write_bmp(fn, g_cv.w, g_cv.h);
            printf("wrote %s (%dx%d)\n", fn, g_cv.w, g_cv.h);
        }
    }
    return 0;
}

/* 预览不需要真正上屏 */
void *framebufferBegin(Framebuffer *fb, u32 *stride) { (void)fb; if (stride) *stride = 1280 * 4; static unsigned char buf[1280 * 4 * 1280]; return buf; }
void framebufferEnd(Framebuffer *fb) { (void)fb; }
