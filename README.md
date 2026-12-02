# Switch Demo（libnx 原生小 demo）

一个能在 Switch 一代掌机上跑的自制程序（homebrew），编译产物是 `.nro`。

不用 SDL、不用引擎，纯 libnx 直接操作帧缓冲，所以体积很小（几十 KB），启动秒开。

## 它会做什么

- 全屏 1280×720 渲染，深蓝渐变背景
- 一个霓虹色圆球在屏幕里弹跳，带渐隐拖尾，颜色随时间循环
- 右下角四颗小灯，实时显示 A / B / X / Y 的按下状态
- 摇杆可以给球施加推力

## 按键

| 按键 | 作用 |
|---|---|
| 左摇杆 / 十字键 | 推球（施力） |
| A | 加速（速度 ×1.2） |
| B | 减速（速度 ×0.8） |
| X | 复位到中心、恢复初速 |
| Y | 反转方向 |
| + | 退出程序 |

## 目录

```
switch-demo/
├── source/main.c            # 全部逻辑都在这一个文件里
├── Makefile                 # devkitPro 标准 libnx 模板
├── README.md
└── .github/workflows/build.yml   # 云端编译，不用本地装工具链
```

## 方式一：本地编译（macOS）

1. 装 devkitPro（约 1.5G，一次就够）：
   - 打开 <https://devkitpro.org/wiki/Getting_Started>
   - macOS 选 `devkitpro-pacman` 安装包，一路默认，装到 `/opt/devkitpro`
2. 装 Switch 工具链：

```bash
sudo /opt/devkitpro/pacman/bin/pacman -S switch-dev
```

3. 编译：

```bash
export DEVKITPRO=/opt/devkitpro
export DEVKITA64=$DEVKITPRO/devkitA64
export PATH=$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH

cd switch-demo
make -j8
```

产物：`switch-demo.nro`

## 方式二：云端编译（推荐，本地什么都不装）

把整个 `switch-demo` 目录推到自己的 GitHub 仓库，Actions 会自动在 `devkitpro/devkita64` 容器里 `make`，
跑完在 Actions 页面的 Artifacts 里直接下载 `switch-demo-nro.zip`。

## 怎么装到 Switch

前提：机器已经能跑自制程序（一代机需要 RCM 短接 + 注入 payload，装好 Atmosphère + hekate）。

1. 把 `switch-demo.nro` 拷到 SD 卡根目录的 `switch/` 文件夹里
   （没有就新建，最终形如 `SD:/switch/switch-demo.nro`）
2. SD 卡插回 Switch，注入开机，进 Atmosphère
3. 进「相册」（Album），就是 hbmenu
4. 选中 `switch-demo` 按 A 运行

返回桌面按 `+`，程序会自己退出；中途卡住按 `Home` 也能回桌面。

## 想改点什么

- 球的大小：`main.c` 里的 `radius`
- 初速：`Ball ball = { ..., 5.0f, 3.4f }`
- 拖尾长度：`enum { TRAIL = 14 }`
- 背景色：背景渐变那段里的三个 `u8 r/g/b`

## 说明

这份代码按 libnx 当前 API 写的（`nwindowGetDefault` + `framebufferCreate`，适配 5.0 以上固件的新帧缓冲接口），
但编写环境里没有 devkitPro 工具链（也没法联网拉取），所以**没有在本机实际编译验证过**。
如果 `make` 报错，把报错贴出来，基本都是模板上的小问题，一两分钟能改好。
