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
    int   vw, vh;      /* 素材分辨率 */
    char  path[128];   /* 实际打开的路径 */
    int   dx, dy, dw, dh;   /* 在画布上的目标矩形 */
} Player;

extern Player g_pl;
extern char g_pl_err[];   /* 最近一次失败的说明，成功时为空串 */

bool player_open(const char *path, int dx, int dy, int dw, int dh);
void player_step(void);
void player_close(void);
void player_toggle(void);
void player_seek_rel(double sec);
void player_seek_abs(double sec);
int  player_frames(void);   /* 已解码的帧数，用来判断到底有没有在解码 */
