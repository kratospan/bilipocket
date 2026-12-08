#pragma once
// 公共视觉件：主题色、界面缩放、竖屏模式、SVG 图标、触摸手势、登录态缓存
#include <borealis.hpp>
#include <functional>
#include <string>

namespace bp {

namespace palette {
const NVGcolor brand    = nvgRGB(0xFB, 0x72, 0x99);
const NVGcolor bg       = nvgRGB(0x0B, 0x0C, 0x0E);
const NVGcolor card     = nvgRGB(0x17, 0x18, 0x1B);
const NVGcolor card2    = nvgRGB(0x21, 0x23, 0x28);
// 比页面底色略亮：按钮聚焦时用它当背景
const NVGcolor nearBg   = nvgRGB(0x24, 0x26, 0x2B);
const NVGcolor text     = nvgRGB(0xF5, 0xF5, 0xF7);
const NVGcolor textWeak = nvgRGB(0x9A, 0xA0, 0xA6);
const NVGcolor textDim  = nvgRGB(0x6B, 0x70, 0x76);
const NVGcolor line     = nvgRGB(0x2A, 0x2D, 0x31);
}  // namespace palette

// 聚焦框：主题粉、只描边、不铺底色
void applyTheme();

// 界面缩放：0 小 1.15× / 1 默认 1.5× / 2 大 2.0×
int scaleLevel();
void setScaleLevel(int level);
float S(float v);   // 横屏用：以 1.15× 设计稿为基准
float P(float v);   // 竖屏用：以 720×1280 设计稿为基准
float M(float v);   // 通用件：竖屏走 P，横屏走 S
int gridCols();     // 当前档位下的网格列数（横屏 4/3/2，竖屏 2/1）
float cardWidthPct();

// 竖屏模式（真旋转 90°），存 config 目录，切换后重建界面
bool portraitMode();
void setPortraitMode(bool on);
void applyPortraitToApp();  // 把模式同步给 borealis

// SVG 图标（会跟随缩放）
brls::View* icon(const std::string& res, float size);
brls::View* iconC(const std::string& res, float size, NVGcolor color);

// 聚焦时只画主题色边框、不铺底色
void focusBorder(brls::View* v);
// 触摸点击（borealis 默认只响应手柄）
void tap(brls::View* v);
void click(brls::View* v, std::function<void()> fn);

class FocusBox : public brls::Box {
public:
    std::function<void(bool)> onFocusChange;
    void onFocusGained() override;
    void onFocusLost() override;
};

brls::View* iconButton(const std::string& res, float boxSize, std::function<void()> onClick,
                       NVGcolor bg = nvgRGB(0x1F, 0x20, 0x22));

// 登录态
bool loggedIn();
const std::string& cachedUserName();
void setCachedUserName(const std::string& name);
void refreshLogin(std::function<void(const std::string&)> cb);

}  // namespace bp
