/* bili.h —— B 站取流（不依赖任何第三方 JSON 库，只做字段抽取） */
#pragma once
#include <stdbool.h>

typedef struct {
    char bvid[16];
    long cid;
    int  dur;        /* 秒 */
} BiliInfo;

/* 取视频基础信息（aid/cid/时长），失败时 bili_error() 给原因 */
bool bili_resolve(const char *bvid, BiliInfo *out);

/* 取一条可直接 GET 下载的合流地址（H.264 + AAC，单文件）。
 * qn: 16=360P / 32=480P / 64=720P（未登录通常只给到 16） */
bool bili_playurl(const BiliInfo *in, int qn, char *url, int cap);

const char *bili_error(void);
