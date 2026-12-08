#include "ui/ui_kit.hpp"

#include <borealis/core/thread.hpp>

#include "core/api_hub.hpp"
#include "utils/config_helper.hpp"
#include "view/svg_image.hpp"

namespace bp {

static std::string g_name;

void applyTheme() {
    // borealis 默认聚焦色是 蓝(#0DB6D5) → 青(#50EFD9) 的过渡，外加近白色底，看着发灰。
    // 这里把两档渐变和底色都改成品牌粉。
    const NVGcolor hi1  = nvgRGB(0xFB, 0x72, 0x99);
    const NVGcolor hi2  = nvgRGB(0xFF, 0xA8, 0xC4);
    const NVGcolor hiBg = nvgRGBA(0xFB, 0x72, 0x99, 70);
    for (auto* t : {&brls::Theme::getLightTheme(), &brls::Theme::getDarkTheme()}) {
        t->addColor("brls/highlight/color1", hi1);
        t->addColor("brls/highlight/color2", hi2);
        t->addColor("brls/highlight/background", hiBg);
        t->addColor("brls/click_pulse", nvgRGBA(0xFB, 0x72, 0x99, 38));
    }
}

brls::View* icon(const std::string& res, float size) {
    auto* v = new SVGImage();
    float s = size > 0 ? size : 26;
    v->setWidth(s);
    v->setHeight(s);
    v->setImageFromSVGRes(res);
    return v;
}

brls::View* iconButton(const std::string& res, float boxSize, std::function<void()> onClick, NVGcolor bg) {
    auto* box = new brls::Box();
    box->setWidth(boxSize);
    box->setHeight(boxSize);
    box->setCornerRadius(boxSize * 0.5f);
    box->setBackgroundColor(bg);
    box->setJustifyContent(brls::JustifyContent::CENTER);
    box->setAlignItems(brls::AlignItems::CENTER);
    box->setFocusable(true);
    box->addView(icon(res, boxSize * 0.55f));
    if (onClick) {
        box->registerClickAction([onClick](brls::View*) {
            onClick();
            return true;
        });
    }
    return box;
}

bool loggedIn() { return ProgramConfig::instance().hasLoginInfo(); }

const std::string& cachedUserName() { return g_name; }

void setCachedUserName(const std::string& name) { g_name = name; }

void refreshLogin(std::function<void(const std::string&)> cb) {
    if (!loggedIn()) {
        g_name.clear();
        if (cb) cb(std::string());
        return;
    }
    api::myInfo([cb](const bilibili::UserResult& u) {
        g_name = u.name;
        if (cb) {
            auto name = u.name;
            brls::sync([cb, name]() { cb(name); });
        }
    }, [cb](const std::string&, int) {
        if (cb) {
            brls::sync([cb]() { cb(std::string()); });
        }
    });
}

}  // namespace bp
