/* md5.h —— 只为了算 B 站 wbi 签名，自带一份实现，不引第三方库 */
#pragma once

/* 把 s 算成 32 位小写十六进制，写进 out（需 33 字节，含结尾 0） */
void md5_hex(const char *s, char out[33]);
