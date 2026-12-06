/* bili.c —— B 站视频取流
 *
 * 链路（全部可以未登录跑通）：
 *   1) /x/web-interface/view?bvid=      → cid
 *   2) /x/web-interface/nav             → wbi_img 里的 img_key / sub_key
 *   3) /x/player/wbi/playurl?bvid&cid&qn=32&fnval=0&wts&w_rid
 *      → data.durl[0].url（单个 mp4，音视频合流，moov 在头部）
 *
 * 选 fnval=0 而不是 DASH 的原因：DASH 是音视频两条流，Switch 上要双解码 +
 * 自己做同步，跑通成本高；合流 mp4 一条流交给 FFmpeg 就行。
 */
#include "bili.h"
#include "net.h"
#include "md5.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#define REFERER "https://www.bilibili.com"

static char s_err[192] = "";
static char s_wbi_key[40] = "";
static long s_wbi_stamp = 0;

const char *bili_error(void) { return s_err; }

/* ---------------- 极简 JSON 取值 ---------------- */

/* 找 key 之后第一个 " 包裹的字符串，写进 out；返回是否找到 */
static bool j_str(const char *js, const char *key, char *out, int cap)
{
    const char *p = strstr(js, key);
    if (!p) return false;
    p += strlen(key);          /* key 自带收尾的引号，p 现在正指向内容首字符 */
    int n = 0;
    while (*p && *p != '"' && n < cap - 8) {
        if (*p == '\\') {
            char e = p[1];
            if (e == 'u') {
                /* B 站把 URL 里的 & 写成 \u0026，标题里还有别的 \uXXXX */
                unsigned v = 0;
                int ok = 1;
                for (int k = 2; k < 6; k++) {
                    char h = p[k];
                    unsigned d;
                    if (h >= '0' && h <= '9') d = (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') d = (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') d = (unsigned)(h - 'A' + 10);
                    else { ok = 0; break; }
                    v = v * 16 + d;
                }
                if (ok) {
                    if (v < 0x80) out[n++] = (char)v;
                    else if (v < 0x800) {
                        out[n++] = (char)(0xC0 | (v >> 6));
                        out[n++] = (char)(0x80 | (v & 0x3F));
                    } else {
                        out[n++] = (char)(0xE0 | (v >> 12));
                        out[n++] = (char)(0x80 | ((v >> 6) & 0x3F));
                        out[n++] = (char)(0x80 | (v & 0x3F));
                    }
                    p += 6;
                    continue;
                }
            }
            if (e) { out[n++] = e; p += 2; continue; }   /* \/ \" \\ 等 */
        }
        out[n++] = *p++;
    }
    out[n] = '\0';
    return n > 0;
}

/* 找 key 之后第一个整数 */
static bool j_num(const char *js, const char *key, long *out)
{
    const char *p = strstr(js, key);
    if (!p) return false;
    p += strlen(key);
    while (*p && (*p < '0' || *p > '9') && *p != '-') p++;
    if (!*p) return false;
    *out = strtol(p, NULL, 10);
    return true;
}

/* ---------------- wbi 签名 ---------------- */

static const int MIX[64] = {
    46, 47, 18, 2, 53, 8, 23, 32, 15, 50, 10, 31, 58, 3, 45, 35,
    27, 43, 5, 49, 33, 9, 42, 19, 29, 28, 14, 39, 12, 38, 41, 13,
    37, 48, 7, 16, 24, 55, 40, 61, 26, 17, 0, 1, 60, 51, 30, 4,
    22, 25, 54, 21, 56, 59, 6, 63, 57, 62, 11, 36, 20, 34, 44, 52,
};

/* 从 .../bfs/wbi/7cd084941338484aae1ad9425b84077c.png 里取 7cd0...077c */
static bool img_key(const char *u, char *out, int cap)
{
    const char *s = strrchr(u, '/');
    if (!s) return false;
    s++;
    int n = 0;
    while (s[n] && s[n] != '.' && n < cap - 1) { out[n] = s[n]; n++; }
    out[n] = '\0';
    return n > 10;
}

static bool get_wbi_key(void)
{
    long now = (long)time(NULL);
    if (s_wbi_key[0] && now - s_wbi_stamp < 3600) return true;   /* 一小时够用 */

    static char buf[16384];
    int n = net_get("https://api.bilibili.com/x/web-interface/nav", REFERER, buf, sizeof(buf));
    if (n < 0) {
        snprintf(s_err, sizeof(s_err), "nav: %s", net_error());
        return false;
    }
    char img[128] = "", sub[128] = "";
    if (!j_str(buf, "\"img_url\":\"", img, sizeof(img)) ||
        !j_str(buf, "\"sub_url\":\"", sub, sizeof(sub))) {
        snprintf(s_err, sizeof(s_err), "nav 里没有 wbi_img（可能被风控）");
        return false;
    }
    char ik[48] = "", sk[48] = "";
    if (!img_key(img, ik, sizeof(ik)) || !img_key(sub, sk, sizeof(sk))) {
        snprintf(s_err, sizeof(s_err), "wbi key 解析失败");
        return false;
    }
    char raw[100];
    snprintf(raw, sizeof(raw), "%s%s", ik, sk);
    for (int i = 0; i < 32; i++) s_wbi_key[i] = raw[MIX[i]];
    s_wbi_key[32] = '\0';
    s_wbi_stamp = now;
    return true;
}

/* ---------------- 对外接口 ---------------- */

bool bili_resolve(const char *bvid, BiliInfo *out)
{
    memset(out, 0, sizeof(*out));
    snprintf(out->bvid, sizeof(out->bvid), "%s", bvid);

    static char url[256];
    snprintf(url, sizeof(url),
             "https://api.bilibili.com/x/web-interface/view?bvid=%s", bvid);

    static char *buf = NULL;
    if (!buf) buf = (char *)malloc(192 * 1024);
    if (!buf) { snprintf(s_err, sizeof(s_err), "内存不足"); return false; }

    int n = net_get(url, REFERER, buf, 192 * 1024);
    if (n < 0) {
        snprintf(s_err, sizeof(s_err), "view: %s", net_error());
        return false;
    }
    long code = -1;
    j_num(buf, "\"code\":", &code);
    if (code != 0) {
        char msg[64] = "";
        j_str(buf, "\"message\":\"", msg, sizeof(msg));
        snprintf(s_err, sizeof(s_err), "view code=%ld %s", code, msg);
        return false;
    }
    long cid = 0, dur = 0;
    if (!j_num(buf, "\"cid\":", &cid) || cid <= 0) {
        snprintf(s_err, sizeof(s_err), "view 里没有 cid");
        return false;
    }
    j_num(buf, "\"duration\":", &dur);
    out->cid = cid;
    out->dur = (int)dur;
    return true;
}

bool bili_playurl(const BiliInfo *in, int qn, char *url, int cap)
{
    if (!get_wbi_key()) return false;

    long wts = (long)time(NULL);
    /* 参数必须按 key 升序拼，w_rid 追加在最后 */
    char q[320];
    snprintf(q, sizeof(q),
             "bvid=%s&cid=%ld&fnval=0&fnver=0&fourk=0&qn=%d&wts=%ld",
             in->bvid, in->cid, qn, wts);

    char sign_in[400];
    snprintf(sign_in, sizeof(sign_in), "%s%s", q, s_wbi_key);
    char rid[33];
    md5_hex(sign_in, rid);

    static char api[640];
    snprintf(api, sizeof(api),
             "https://api.bilibili.com/x/player/wbi/playurl?%s&w_rid=%s", q, rid);

    static char *buf = NULL;
    if (!buf) buf = (char *)malloc(192 * 1024);
    if (!buf) { snprintf(s_err, sizeof(s_err), "内存不足"); return false; }

    int n = net_get(api, REFERER, buf, 192 * 1024);
    if (n < 0) {
        snprintf(s_err, sizeof(s_err), "playurl: %s", net_error());
        return false;
    }
    long code = -1;
    j_num(buf, "\"code\":", &code);
    if (code != 0) {
        char msg[64] = "";
        j_str(buf, "\"message\":\"", msg, sizeof(msg));
        snprintf(s_err, sizeof(s_err), "playurl code=%ld %s", code, msg);
        return false;
    }
    /* durl 里第一条的 url */
    const char *d = strstr(buf, "\"durl\":");
    if (!d) { snprintf(s_err, sizeof(s_err), "playurl 没有 durl（可能是 DASH 专属视频）"); return false; }
    if (!j_str(d, "\"url\":\"", url, cap)) {
        snprintf(s_err, sizeof(s_err), "durl 里没有 url");
        return false;
    }
    if (strncmp(url, "http", 4) != 0) {
        snprintf(s_err, sizeof(s_err), "url 格式异常: %.24s", url);
        return false;
    }
    return true;
}
