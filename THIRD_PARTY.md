# 第三方组件与许可

本项目自身代码以 **Apache License 2.0** 发布（见 `LICENSE`）。为了能商用，下面的依赖都刻意选了宽松许可或明确可商用的许可，**没有**引入任何 GPL 代码。

| 组件 | 位置 | 许可 | 说明 |
| --- | --- | --- | --- |
| libnx | 工具链 | ISC | Switch 自制程序运行库（framebuffer / hid / audout / pl / romfs） |
| stb_truetype v1.28 | `third_party/stb_truetype.h` | Public Domain / MIT 双许可 | 运行时把 TTF 轮廓栅格化成灰度位图 |
| FFmpeg | `dkp-pacman` 的 `switch-ffmpeg` | LGPL-2.1-or-later（取决于构建选项） | 解封装、H.264/AAC 解码 |
| zlib / bzip2 / mbedTLS / libass / fribidi / dav1d | 工具链 | zlib / bzip2 / Apache-2.0 / ISC / LGPL / BSD | FFmpeg 的依赖 |

## FFmpeg 的商用注意点

FFmpeg 默认按 **LGPL** 分发，动态或静态链接都可以商用，但要满足：

1. 保留许可与版权声明（本文件 + `LICENSE` 已覆盖说明义务）；
2. **允许用户替换 FFmpeg**：静态链接时需同时提供可重新链接的目标文件，或改为动态链接；
3. 如果用的 FFmpeg 构建带了 `--enable-gpl`（例如 x264），整个产物会变成 GPL。发布前请确认所用构建的 `ffmpeg -buildconf` 里没有 `--enable-gpl`。

## 关于同类开源项目

界面与播放层的设计思路参考了 wiliwili（xfangfang，GPL-3.0）**公开的行为与参数**，但**没有拷贝其代码**：

- 播放器策略（`vd-lavc-dr=no`、`vd-lavc-threads=4`、probesize/analyzeduration 等）属于 mpv 的公开配置项；
- 字体方案（系统共享字体 + 运行时栅格化）是 libnx 公开 API（`plGetSharedFontByType`）的正常用法；
- 触屏与手势阈值（24px 判定拖动、250ms 判定长按）是按体验定的数值，非代码搬运。

如需核对，可用 `git log` 与文件历史逐一比对；本项目所有源文件均为独立编写。
