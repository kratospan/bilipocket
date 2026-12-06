# BiliPocket · 哔哩口袋

Nintendo Switch 上的第三方哔哩哔哩客户端，**原生应用**：界面用 C 在软件画布上一像素一像素画，视频用 FFmpeg 自己解码，声音走 `audout`，字体用系统共享字体运行时栅格化。没有网页壳，没有 WebApplet，不是 HTML 打包的。

产物是单个 `BiliPocket.nro`。

许可：**Apache-2.0**（可商用）。依赖清单见 [THIRD_PARTY.md](THIRD_PARTY.md)。

## 现在能做什么

| 页面 | 内容 |
| --- | --- |
| 横屏首页 | 左侧图标栏（推荐/分区/动态/收藏/我的）+ 顶栏（Logo、搜索、登录、主题）+ 4×3 视频宫格 |
| 横屏播放详情 | 视频区 + 右侧评论区 + 作者卡片，底部一整条控件栏 |
| 竖屏推荐流 | 720×1280 逻辑画布整块顺时针旋转 90°，视频号式满屏、顶部频道标签、底部标签栏 |
| 播放控件 | 播放/暂停 · 时间 · 进度条（带大圆点）· 倍速 · 音量竖条（贴在音量键上方）· 全屏；5 秒不动自动隐藏 |

## 按键与触屏

| 按键 | 作用 |
| --- | --- |
| 十字键 | 横屏移动焦点 / 竖屏上下切流 |
| A | 进入详情 / 播放暂停 |
| B | 返回 |
| X | 横竖屏切换 |
| L / R | 快退 / 快进 10 秒（播放页） |
| 上 / 下 | 音量 +/-（播放页） |
| Y | 调试面板（romfs / 字体来源 / 解码状态 / 错误信息） |
| + | 退出程序 |

触屏同一套逻辑：点卡片进详情、点画面显隐控件、点播放/暂停、进度条拖动、音量条拖动、横屏顶栏最右旋转图标与竖屏右上角旋转按钮切横竖屏、竖屏上下滑切流。

> 竖屏是把 720×1280 的画布整块旋转后输出到 1280×720 的屏幕，所以要像刷视频号那样把机器转 90° 才是正的，这是刻意的。

## 字体

不再预烘点阵。启动时按顺序取系统共享字体（`plGetSharedFontByType`：简中 → 扩展简中 → 繁中 → 标准），用 `stb_truetype` 在**目标像素尺寸**上现栅格化，带灰阶抗锯齿；小于 20px 的字号按 2 倍超采样再降采样，避免细笔画发糊。所以字号想多大就多大，改文案也不用重新烘字库。

取不到系统字体时依次退回 `sdmc:/switch/bilipocket/font.ttf`、`romfs:/font.ttf`，最后退回 `romfs/font.bin`（旧的预烘点阵）。按 Y 的面板里 `font` 一项会直接写出当前来源：`sys1` / `file` / `atlas` / `none`。

## 视频

播放链路：**整块读进内存 → 自定义 `AVIOContext` → libavformat 解封装 → libavcodec 解码 → swscale 缩放 → 贴进画布**。

这样 romfs 和 sdmc 一视同仁，不依赖 FFmpeg 编译时是否裁掉了文件协议。解不开时视频区会直接印出失败原因（`fopen 失败` / `avformat_open_input: ...` / `find_stream_info: ...`），按 Y 能看到完整面板。

## 装机

1. 把 `BiliPocket.nro` 放到 `sd:/switch/bilipocket/BiliPocket.nro`。
2. hbmenu 里点开即可；建议按住 `R` 打开任意游戏进入 hbmenu（applet 模式内存更宽松）。
3. 演示片源与兜底字库已打进 NRO 的 romfs（`romfs/clipw.mp4`、`romfs/clipv.mp4`、`romfs/font.bin`），不用额外拷文件。

想换自己的片源，放到内存卡做兜底即可：

```
sd:/switch/bilipocket/videos/clipw.mp4   # 横屏 16:9
sd:/switch/bilipocket/videos/clipv.mp4   # 竖屏 9:16
```

## 结构

```
source/main.c        页面、焦点、触摸、按键、主循环、调试面板
source/gfx.h|gfx.c   软件画布：矩形/圆角/圆/渐变/字体/旋转输出
source/player.h|c    内存 AVIO + FFmpeg 解码 → 直接贴进画布；音频走 audout
third_party/         stb_truetype.h（public domain）
tools/gen_font.py    旧的预烘字库生成器，现在只用于兜底 font.bin
romfs/               兜底 font.bin + 两段演示片源
```

## 编译

本地没有 devkitPro 也能编，推上去让 GitHub Actions 编：

```bash
git add -A && git commit -m "..." && git push
```

`.github/workflows/build.yml` 在 `devkitpro/devkita64:latest` 容器里装 `switch-ffmpeg` 后 `make`；推 `v*` tag 会自动建 Release 挂上 `BiliPocket.nro`；构建失败也会把 `build.log` 推到 `ci-log` 分支方便排查。

本地编译：

```bash
export DEVKITPRO=/opt/devkitpro
dkp-pacman -S switch-ffmpeg
make -j$(nproc)
```

## 还没做的

- 登录、真接口、弹幕、评论分页都还没接，现在是固定文案 + 两段演示片源。
- 焦点只在横屏宫格内移动，侧栏/顶栏按钮还不能按。
- 只支持 H.264/AAC 的 mp4；4K 片源在真机上会掉帧。
