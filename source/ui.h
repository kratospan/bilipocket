/* ui.h —— 页面与交互层（纯绘制，不含任何 libnx 服务调用，可在电脑上离屏渲染） */
#pragma once
#include <switch.h>
#include <stdbool.h>

#define SCR_W 1280
#define SCR_H 720
#define PW    720
#define PH    1280

typedef struct { int x, y, w, h; } Rect;
static inline Rect R(int x, int y, int w, int h) { Rect r; r.x=x; r.y=y; r.w=w; r.h=h; return r; }

typedef enum { MODE_LAND = 0, MODE_PORT } UMode;
typedef enum { PG_RECO = 0, PG_SECT, PG_DYN, PG_FAV, PG_ME, PG_PLAY, PG_SET, PG_ABOUT } Page;

typedef struct {
    UMode mode;
    Page  page;
    Page  prev;      /* 从哪一页进的详情，B 返回用 */
    int   nav;       /* 当前一级页 0..4 */
    int   sel;       /* 页内选中项 */
    int   vid;       /* 正在播 / 要播的条目 */
    int   cat;       /* 分区页选中的分区 */
    bool  nav_focus; /* 键盘焦点是否在一级导航上 */
    bool  show_ctl;  /* 播放页控制条是否显示 */
    bool  debug;     /* 调试面板 */
    bool  logged;
    int   dlg;       /* 0=无 1=扫码登录弹窗 */
    int   full;      /* 横屏播放页是否全屏（视频铺满 1280x720） */
    int   vol_show;  /* 音量滑条是否展开（点音量图标才出，超时自动收） */
    int   touch_x, touch_y, touch_n;  /* 调试用：最近一次触摸 */
    int   feed_dy;   /* 竖屏推荐流：当前条相对顶部的拖拽位移（负=已向上拖出） */
    int   sy;        /* 当前列表页滚动偏移 */
    int   sy_max;    /* 由 ui_draw 回填的滚动上限 */
} UiState;

/* 命中结果 */
enum {
    HIT_NONE = 0, HIT_NAV, HIT_ITEM, HIT_ROTATE, HIT_PLAYPAUSE, HIT_SEEK,
    HIT_VOL, HIT_VOLSLIDE, HIT_FULL, HIT_LOGIN, HIT_AVATAR, HIT_SEARCH, HIT_CAT, HIT_BACK
};

typedef struct { int kind, idx; } UiHit;

/* 控制条几何（画与拖共用一套，避免按下和绘制位置对不上） */
typedef struct {
    int px0, px1;      /* 进度条左右 */
    int vtop, vbot;    /* 音量条上下 */
    int play_x, play_y, play_r;
    int vol_x;
    int full_x, full_y;
    int y;             /* 控制条基线 */
} UiBar;

void  ui_draw(UiState *st);
UiHit ui_hit(const UiState *st, int x, int y);
void  ui_bar(const UiState *st, UiBar *b);
/* 屏幕物理坐标 → 画布坐标（竖屏要转回来） */
void  ui_map_touch(const UiState *st, int sx, int sy, int *cx, int *cy);

/* 每条卡片背后的真实 BV 号，ui.c 定义，main.c 取流时用 */
extern const char *const V_BVID[];
