/* player.h —— FFmpeg 解码，帧先放自己的缓冲，再由 UI 贴进画布 */
#pragma once
#include <switch.h>
#include <stdbool.h>

typedef struct {
    bool  open;
    bool  playing;
    bool  eof;
    bool  has_audio;
    float volume;           /* 0..1 */
    double pos;             /* 播放位置（秒） */
    double dur;
    int   vw, vh;           /* 素材分辨率 */
    char  path[128];        /* 实际打开的路径 */
    int   dx, dy, dw, dh;   /* 在画布上的目标矩形 */
} Player;

extern Player g_pl;
extern char g_pl_err[];     /* 最近一次失败的说明，成功时为空串 */

bool player_open(const char *path, int dx, int dy, int dw, int dh);
bool player_relayout(int dx, int dy, int dw, int dh); /* 已打开后改显示矩形（重算缩放） */
void player_step(void);
void player_close(void);

/* 边下边播：打开前调 player_set_live()，下载结束后调 player_set_done()。
 * 本地完整文件不需要调用（默认就是 done）。 */
void player_set_live(void);
void player_set_done(void);
/* 是否正在等数据（下载没追上播放位置） */
bool player_buffering(void);
void player_toggle(void);
void player_seek_rel(double sec);
void player_seek_abs(double sec);
int  player_frames(void);      /* 已解码的帧数，用来判断到底有没有在解码 */
bool player_has_frame(void);   /* 是否解出过至少一帧 */
void player_blit(void);        /* 把最近一帧贴进画布（由 UI 决定时机） */
const char *player_audio_status(void);
