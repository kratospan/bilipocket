# BiliPocket · 哔哩口袋（Switch 原生版，libnx + FFmpeg）

**不是网页壳，也不是 WebApplet。** 界面用 C 自己在软件画布上一像素一像素画出来，视频用 FFmpeg 自己解码，声音走 `audout`。产物仍然是单个 `BiliPocket.nro`。

## 现在能做什么

| 页面 | 内容 |
| --- | --- |
| 横屏首页 | 左侧图标栏（推荐/分区/动态/收藏/我的）+ 顶栏（Logo、搜索、登录、主题）+ 4×3 视频宫格 |
| 横屏播放详情 | 视频区 + 右侧评论区 + 作者卡片，底部一整条控件栏 |
| 竖屏推荐流 | 720×1280 逻辑画布整块顺时针旋转 90°，视频号式满屏、顶部频道标签、底部标签栏 |
| 播放控件 | 播放/暂停 · 时间 · 进度条（带大圆点）· 倍速 · 音量竖条（贴在音量键上方）· 全屏；5 秒不动自动隐藏 |

## 按键

触摸也一样能用：卡片点开、播放/暂停、进度条拖动、音量条拖动、右上角旋转按钮（竖屏）/ 横屏顶栏最右的旋转图标切换横竖屏、竖屏上下滑切流。

| 按键 | 作用 |
| --- | --- |
| 十字键 | 横屏移动焦点 / 竖屏上下切流 |
| A | 进入详情 / 播放暂停 |
| B | 返回 |
| X | 横竖屏切换 |
| L / R | 快退 / 快进 10 秒（播放页） |
| 上 / 下 | 音量 +/-（播放页） |
| Y | 调试面板（romfs/字体/视频解码状态/错误信息） |
| + | 退出程序 |

> 竖屏是把 720×1280 的画布**整块旋转**后输出到 1280×720 的屏幕，所以你要像刷视频号那样把机器转 90° 才是正的。这是刻意的，不是 bug。

## 装机

1. 把 `BiliPocket.nro` 丢到 SD 卡 `sd:/switch/bilipocket/BiliPocket.nro`。
2. 启动器（hbmenu）里点开即可；建议按住 `R` 打开任意游戏进入 hbmenu（applet 模式内存更宽松）。
3. 演示片源和字体已经打进 NRO 的 romfs（`romfs/font.bin`、`romfs/clipw.mp4`、`romfs/clipv.mp4`），**不用额外拷文件**。

想换自己的片源，也可以放到 SD 卡上做兜底：

```
sd:/switch/bilipocket/videos/clipw.mp4   # 横屏 16:9
sd:/switch/bilipocket/videos/clipv.mp4   # 竖屏 9:16
```

romfs 里的找不到时会自动落到这两个路径。

## 结构

```
source/main.c     页面、焦点、按键、主循环
source/gfx.h|c     软件画布：矩形/圆角/圆/渐变/点阵字体/旋转输出
source/player.h|c  FFmpeg 解码 → 直接贴进画布；音频走 audout
tools/gen_font.py  扫描源码里用到的字符，用系统中文字体渲染成 romfs/font.bin
romfs/             font.bin + 两段演示片源（打包进 NRO）
```

字体是 **48×52 点阵按需子集**，绘制时按面积平均降采样，所以小字号也不糊。：`gen_font.py` 只把源码字符串里真正出现的字渲染进 `font.bin`（当前 303 个字，187 KB），改了界面文案后记得重跑一次：

```bash
python3 tools/gen_font.py
```

容器格式：`FNT1` + `count/cell_w/cell_h/bitmap_offset` + `count × {u32 codepoint, u16 adv, u16 pad}`（按码点升序，供二分查找）+ 灰度位图。

## 编译

本地没有 devkitPro 也能编——推上去让 GitHub Actions 编：

```bash
git add -A && git commit -m "原生版" && git push
```

Actions 里跑 `make`，容器 `devkitpro/devkita64:latest`，先 `dkp-pacman -S switch-ffmpeg` 装解码库，产物 `BiliPocket.nro`。推 tag（`v1.2.0`）会自动建 Release 挂上 NRO。

本地编译（装了 devkitPro 的话）：

```bash
export DEVKITPRO=/opt/devkitpro
dkp-pacman -S switch-ffmpeg
make -j$(nproc)
```

## 还没做的

- 登录、真接口、弹幕、评论分页都还没接，现在是固定文案 + 两段演示片源。
- 焦点只在横屏宫格内移动，侧栏/顶栏按钮还不能按。
- 只支持 H.264/AAC 的 mp4；4K 片源在真机上会掉帧。
