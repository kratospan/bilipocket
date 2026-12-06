/* player.h —— FFmpeg 解码 + 直接画进画布 */
#pragma once
#include <switch.h>
#include <stdbool.h>

typedef struct {
    bool  open;
    bool  playing;
    bool  eof;
    bool  has_audio;
    float volume;      /* 0..1 */
    double pos;        /* 播放位置（秒） */
    double dur;
    int   dx, dy, dw, dh;   /* 在画布上的目标矩形 */
} Player;

extern Player g_pl;

bool player_open(const char *path, int dx, int dy, int dw, int dh);
void player_step(void);
void player_close(void);
void player_toggle(void);
void player_seek_rel(double sec);
