/* net.c —— 用 curl 做 HTTPS 访问
 *
 * Switch 上没有系统 CA，B 站又是全站 HTTPS，所以这里关掉证书校验
 * （自用客户端，不传任何私密数据；登录 cookie 走同一通道）。
 */
#include "net.h"

#include <switch.h>
#include <curl/curl.h>

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static bool s_inited = false;
/* 退出播放页时置 1，正在跑的请求会在进度回调里看到并中止 */
static volatile int s_cancel = 0;

void net_cancel(void) { s_cancel = 1; }
static char s_err[192] = "";
/* 未登录也要带一个 buvid，B 站风控有时会挑没有这个 cookie 的请求 */
static char s_cookie[512] = "buvid3=0";

void net_set_cookie(const char *c)
{
    snprintf(s_cookie, sizeof(s_cookie), "%s", c && c[0] ? c : "buvid3=0");
}
const char *net_cookie(void) { return s_cookie; }

const char *net_error(void) { return s_err; }

bool net_init(void)
{
    if (s_inited) return true;
    /* 先起 socket：curl 的 DNS 解析走 libnx 的 getaddrinfo */
    if (R_FAILED(socketInitializeDefault())) {
        snprintf(s_err, sizeof(s_err), "socketInitializeDefault 失败（没网？）");
        return false;
    }
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        snprintf(s_err, sizeof(s_err), "curl_global_init 失败");
        socketExit();
        return false;
    }
    s_inited = true;
    return true;
}

void net_exit(void)
{
    if (!s_inited) return;
    curl_global_cleanup();
    socketExit();
    s_inited = false;
}

/* ---------------- 公共请求设置 ---------------- */

#define NET_UA \
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 " \
    "(KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"

static CURL *make_handle(const char *url, const char *referer)
{
    CURL *c = curl_easy_init();
    if (!c) return NULL;
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, NET_UA);
    if (referer) curl_easy_setopt(c, CURLOPT_REFERER, referer);
    curl_easy_setopt(c, CURLOPT_COOKIE, s_cookie);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 6L);
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");       /* 自动 deflate/br */
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);              /* 线程里必须 */
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(c, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1024L);    /* 8 秒没到 1KB 就断 */
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 8L);
    return c;
}

static void set_error(CURLcode rc, const char *what)
{
    if (rc != CURLE_OK)
        snprintf(s_err, sizeof(s_err), "%s: %s", what, curl_easy_strerror(rc));
    else
        snprintf(s_err, sizeof(s_err), "%s: 未知错误", what);
}

/* 只用来检查取消，不关心进度数值 */
static int xfer_info_common(void *ud, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t e)
{
    (void)ud; (void)a; (void)b; (void)c; (void)e;
    return s_cancel ? 1 : 0;
}

/* ---------------- GET 到内存 ---------------- */

typedef struct { char *buf; int cap; int len; int trunc; } Mem;

static size_t wr_mem(char *p, size_t sz, size_t n, void *ud)
{
    Mem *m = (Mem *)ud;
    size_t add = sz * n;
    if (m->cap <= 0) return 0;
    if (m->len + (int)add > m->cap - 1) {
        int room = m->cap - 1 - m->len;
        if (room > 0) { memcpy(m->buf + m->len, p, (size_t)room); m->len += room; }
        m->trunc = 1;
        return add;                /* 假装吃下，让 curl 正常收尾，避免报错 */
    }
    memcpy(m->buf + m->len, p, add);
    m->len += (int)add;
    return add;
}

int net_get(const char *url, const char *referer, char *buf, int cap)
{
    if (!s_inited) { snprintf(s_err, sizeof(s_err), "net_init 没跑"); return -1; }
    if (!url || !buf || cap < 2) return -1;

    s_cancel = 0;
    CURL *c = make_handle(url, referer);
    if (!c) { snprintf(s_err, sizeof(s_err), "curl_easy_init 失败"); return -1; }

    Mem m = { buf, cap, 0, 0 };
    buf[0] = '\0';
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, wr_mem);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &m);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, xfer_info_common);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, NULL);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);

    CURLcode rc = curl_easy_perform(c);
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(c);

    buf[m.len] = '\0';
    if (rc != CURLE_OK) { set_error(rc, "请求失败"); return -1; }
    if (code != 200) {
        snprintf(s_err, sizeof(s_err), "HTTP %ld", code);
        return -1;
    }
    return m.len;
}

/* ---------------- GET 到文件 ---------------- */

typedef struct { FILE *f; NetProgress cb; long long got; long long total; long long flushed; } Dl;

static size_t wr_file(char *p, size_t sz, size_t n, void *ud)
{
    Dl *d = (Dl *)ud;
    size_t add = sz * n;
    size_t w = fwrite(p, 1, add, d->f);
    d->got += (long long)w;
    /* 每 256KB 落一次盘：播放器是边下边读的，stdio 缓冲不刷出去它就读不到 */
    if (d->got - d->flushed >= 256 * 1024) {
        fflush(d->f);
        d->flushed = d->got;
    }
    if (d->cb) d->cb(d->got, d->total);
    return w;
}

static int xfer_info(void *ud, curl_off_t dt, curl_off_t dl, curl_off_t ult, curl_off_t uln)
{
    (void)dt; (void)ult; (void)uln;
    Dl *d = (Dl *)ud;
    /* CDN 会 302 跳节点，dl 在每次跳转后重算；取历史最大值才不会被算成 >100% */
    if (d && (long long)dl > d->total) d->total = (long long)dl;
    return s_cancel ? 1 : 0;
}

bool net_download(const char *url, const char *referer, const char *path, NetProgress cb)
{
    if (!s_inited) { snprintf(s_err, sizeof(s_err), "net_init 没跑"); return false; }
    if (!url || !path) return false;

    FILE *f = fopen(path, "wb");
    if (!f) { snprintf(s_err, sizeof(s_err), "打不开 %s", path); return false; }

    s_cancel = 0;
    CURL *c = make_handle(url, referer);
    if (!c) { fclose(f); remove(path); snprintf(s_err, sizeof(s_err), "curl_easy_init 失败"); return false; }

    /* 视频是二进制，不要协商压缩：有的 CDN 会带 Content-Encoding 头但
     * 长度对不上，curl 就报 "partial file" 把整段作废 */
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, NULL);

    Dl d = { f, cb, 0, 0, 0 };
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, wr_file);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &d);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, xfer_info);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &d);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 900L);             /* 大文件给足 15 分钟 */
    curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 128 * 1024L);

    CURLcode rc = curl_easy_perform(c);
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(c);
    fclose(f);

    if (rc != CURLE_OK) {
        set_error(rc, s_cancel ? "已取消" : "下载失败");
        remove(path);
        return false;
    }
    if (code != 200 && code != 206) {
        snprintf(s_err, sizeof(s_err), "下载 HTTP %ld", code);
        remove(path);
        return false;
    }
    if (d.got <= 0) {
        snprintf(s_err, sizeof(s_err), "下载到 0 字节");
        remove(path);
        return false;
    }
    return true;
}
