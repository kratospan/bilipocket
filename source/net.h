/* net.h —— curl 封装的 HTTPS 访问层
 *
 * 只在主线程调用 net_init()；之后 net_get / net_download 可以在后台线程跑，
 * 每次调用内部各建一个 easy handle，互不共享。
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

/* 下载进度回调：got/total 字节，total 为 0 表示服务端没给 Content-Length */
typedef void (*NetProgress)(long long got, long long total);

bool net_init(void);
void net_exit(void);

/* GET 到内存，返回正文长度；失败返回 -1，原因写进 net_error()。
 * 超过 cap-1 的部分丢弃，并把长度截到 cap-1。 */
int  net_get(const char *url, const char *referer, char *buf, int cap);

/* GET 到文件，返回 false 时 net_error() 说明原因 */
bool net_download(const char *url, const char *referer, const char *path, NetProgress cb);

const char *net_error(void);

/* 登录后把 SESSDATA 等塞进来；不调用则用默认的 buvid3=0 */
void net_set_cookie(const char *c);
const char *net_cookie(void);

/* 中止正在进行的请求（退出播放页用） */
void net_cancel(void);
