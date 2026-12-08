#pragma once
// 公共视觉件：主题色、SVG 图标、登录态缓存
#include <borealis.hpp>
#include <functional>
#include <string>

namespace bp {

namespace palette {
// 品牌粉（B 站主色）
const NVGcolor brand     = nvgRGB(0xFB, 0x72, 0x99);
const NVGcolor brandDim  = nvgRGB(0xC5, 0x5A, 0x79);
const NVGcolor bg        = nvgRGB(0x17, 0x18, 0x1A);
const NVGcolor card      = nvgRGB(0x23, 0x24, 0x27);
const NVGcolor chip      = nvgRGB(0x1F, 0x20, 0x22);
const NVGcolor text      = nvgRGB(0xE7, 0xE7, 0xE9);
const NVGcolor textWeak  = nvgRGB(0x94, 0x99, 0xA0);
const NVGcolor line      = nvgRGB(0x2E, 0x2F, 0x33);
}  // namespace palette

// 把聚焦框改回主题粉（覆盖 borealis 默认的蓝白渐变）
void applyTheme();

// 生成 26×26 设计尺寸的 SVG 图标，res 形如 "svg/ico-home.svg"
brls::View* icon(const std::string& res, float size);

// 图标按钮：圆形底 + 图标 + 可聚焦 + 点击动作
brls::View* iconButton(const std::string& res, float boxSize, std::function<void()> onClick,
                       NVGcolor bg = nvgRGB(0x1F, 0x20, 0x22));

// 登录态
bool loggedIn();
// 已缓存的昵称（未拉取到则为空）
const std::string& cachedUserName();
void setCachedUserName(const std::string& name);
// 拉一次账号信息刷新缓存，回调在 UI 线程执行；未登录会给空串
void refreshLogin(std::function<void(const std::string&)> cb);

}  // namespace bp
