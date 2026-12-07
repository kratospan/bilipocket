# BiliPocket（新）· 基于 wiliwili 技术方案重写的界面层

## 定位
底层能力全部沿用 wiliwili（B站接口、mpv 播放、deko3d 渲染、手柄/触摸、资源加载、NRO 打包），
界面层按我们先前的网页版方案从零重写，不复用 wiliwili 的 activity/view。

## 复用（只读引用，不改）
- wiliwili/source/api/**        B站接口（登录、推荐、搜索、视频流、评论）
- wiliwili/source/utils/**      配置、图片、数字格式化
- external mpv (switch-libmpv_deko3d)
- borealis（布局/渲染/输入）——仅用其框架，不用它的现成页面

## 新建
- bilipocket/source/main.cpp            应用入口
- bilipocket/source/ui/theme.cpp        粉色主题令牌
- bilipocket/source/ui/home.cpp         首页信息流
- bilipocket/source/ui/player.cpp       播放页（视频在上、评论在下）
- bilipocket/source/ui/nav.cpp          底部导航

## 版式（按网页版方案）
- 竖屏为主：720x1280 逻辑画布
- 首页卡片：16:9 大图，标题两行截断，UP 主·播放量单行
- 播放页：视频区在上（16:9），下方标题 / UP主三连 / 评论区
- 横屏：首页 4×3 宫格，播放页视频在左、信息评论在右
- 色板：品牌粉 #FB7299，背景 #17181A，卡片 #232427，正文 #E7E7E9，次要 #9499A0

## 构建
scripts/build_switch_deko3d.sh 不变（产物名 wiliwili.nro），入口在 bilipocket/main.cpp
