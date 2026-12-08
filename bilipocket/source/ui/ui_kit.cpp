#include "ui/ui_kit.hpp"

#include <borealis/core/thread.hpp>
#include <borealis/core/touch/tap_gesture.hpp>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "core/api_hub.hpp"
#include "utils/config_helper.hpp"
#include "view/svg_image.hpp"

#ifdef USE_LIBROMFS
#include <romfs/romfs.hpp>
#endif

namespace bp {

static std::string g_name;
static int g_scaleLevel = -1;
static int g_portrait   = -1;

// 三档：小 1.15× / 默认 1.5× / 大 2.0×；1.15× 就是旧版设计基准
static const float kScales[] = {1.15f, 1.50f, 2.00f};

static std::string cfgPath(const char* name) {
    std::stringstream path;
    path << ProgramConfig::instance().getConfigDir() << "/" << name;
    return path.str();
}

int scaleLevel() {
    if (g_scaleLevel < 0) {
        std::ifstream f(cfgPath("ui_scale.txt"));
        int lv = -1;
        if (f >> lv && lv >= 0 && lv <= 2)
            g_scaleLevel = lv;
        else
            g_scaleLevel = 1;  // 默认 1.5×
    }
    return g_scaleLevel;
}

void setScaleLevel(int level) {
    if (level < 0) level = 0;
    if (level > 2) level = 2;
    g_scaleLevel = level;
    std::ofstream f(cfgPath("ui_scale.txt"), std::ios::trunc);
    f << level;
}

float S(float v) {
    // 1.15× 档下 S() == 1，旧版设计原尺寸
    return v * (kScales[scaleLevel()] / 1.15f);
}

float M(float v) {
    // 图标等通用件：横屏走 S，竖屏走 P
    return portraitMode() ? P(v) : S(v);
}

float P(float v) {
    // 竖屏设计稿按 1.5× 画，这里让它正好等于 1
    return v * (kScales[scaleLevel()] / 1.50f);
}

int gridCols() {
    if (portraitMode()) return scaleLevel() >= 2 ? 1 : 2;
    switch (scaleLevel()) {
        case 0: return 4;
        case 1: return 3;
        default: return 2;
    }
}

float cardWidthPct() {
    int cols = gridCols();
    if (portraitMode()) return cols == 1 ? 96.0f : 47.0f;
    switch (cols) {
        case 4: return 23.5f;
        case 3: return 31.8f;
        default: return 48.2f;
    }
}

bool portraitMode() {
    if (g_portrait < 0) {
        std::ifstream f(cfgPath("ui_portrait.txt"));
        int v = 0;
        if (f >> v && v == 1)
            g_portrait = 1;
        else
            g_portrait = 0;
    }
    return g_portrait == 1;
}

void setPortraitMode(bool on) {
    g_portrait = on ? 1 : 0;
    std::ofstream f(cfgPath("ui_portrait.txt"), std::ios::trunc);
    f << g_portrait;
    applyPortraitToApp();
}

void applyPortraitToApp() { brls::Application::setUIPortrait(portraitMode()); }

void applyTheme() {
    const NVGcolor hi1  = nvgRGB(0xFB, 0x72, 0x99);
    const NVGcolor hi2  = nvgRGB(0xFB, 0x72, 0x99);
    const NVGcolor hiBg = nvgRGBA(0x00, 0x00, 0x00, 0x00);
    for (auto* t : {&brls::Theme::getLightTheme(), &brls::Theme::getDarkTheme()}) {
        t->addColor("brls/highlight/color1", hi1);
        t->addColor("brls/highlight/color2", hi2);
        t->addColor("brls/highlight/background", hiBg);
        t->addColor("brls/click_pulse", nvgRGBA(0xFB, 0x72, 0x99, 24));
    }
}

static std::string readSvg(const std::string& res) {
#ifdef USE_LIBROMFS
    auto image = romfs::get(res);
    return std::string((const char*)image.string().data(), image.size());
#else
    std::ifstream f(std::string(BRLS_RESOURCES) + "/" + res);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
#endif
}

static std::string hexOf(NVGcolor c) {
    char buf[8];
    snprintf(buf, sizeof(buf), "#%02X%02X%02X", (int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255));
    return std::string(buf);
}

brls::View* icon(const std::string& res, float size) {
    auto* v = new SVGImage();
    float s = M(size > 0 ? size : 26);
    v->setWidth(s);
    v->setHeight(s);
    v->setImageFromSVGRes(res);
    return v;
}

brls::View* iconC(const std::string& res, float size, NVGcolor color) {
    auto* v = new SVGImage();
    float s = M(size > 0 ? size : 26);
    v->setWidth(s);
    v->setHeight(s);
    std::string svg = readSvg(res);
    std::string hex = hexOf(color);
    for (const char* from : {"#61666D", "#61666d", "#FFFFFF", "#ffffff", "#FF6699", "#ff6699",
                             "#0DB6D5", "#50EFD9", "#9AA0A6", "#6B7076"}) {
        std::size_t pos = 0;
        while ((pos = svg.find(from, pos)) != std::string::npos) {
            svg.replace(pos, 7, hex);
            pos += 7;
        }
    }
    if (svg.empty()) {
        v->setImageFromSVGRes(res);
    } else {
        v->setImageFromSVGString(svg);
    }
    return v;
}

void focusBorder(brls::View* v) {
    if (!v) return;
    v->setHideHighlightBackground(true);
    v->setHideHighlightBorder(false);
    v->setHighlightPadding(M(2));
    v->setHighlightCornerRadius(M(12));
}

void tap(brls::View* v) {
    if (!v) return;
    v->addGestureRecognizer(new brls::TapGestureRecognizer(v));
}

void click(brls::View* v, std::function<void()> fn) {
    if (!v) return;
    v->setFocusable(true);
    v->registerClickAction([fn](brls::View*) {
        if (fn) fn();
        return true;
    });
    tap(v);
}

void FocusBox::onFocusGained() {
    brls::Box::onFocusGained();
    if (onFocusChange) onFocusChange(true);
}

void FocusBox::onFocusLost() {
    brls::Box::onFocusLost();
    if (onFocusChange) onFocusChange(false);
}

brls::View* iconButton(const std::string& res, float boxSize, std::function<void()> onClick, NVGcolor bg) {
    auto* box = new FocusBox();
    box->setWidth(M(boxSize));
    box->setHeight(M(boxSize));
    box->setCornerRadius(M(boxSize) * 0.5f);
    box->setBackgroundColor(bg);
    box->setJustifyContent(brls::JustifyContent::CENTER);
    box->setAlignItems(brls::AlignItems::CENTER);
    box->setFocusable(true);
    focusBorder(box);
    box->setHighlightCornerRadius(M(boxSize) * 0.5f);
    box->addView(icon(res, boxSize * 0.55f));
    box->onFocusChange = [box, bg](bool on) { box->setBackgroundColor(on ? palette::nearBg : bg); };
    if (onClick) {
        box->registerClickAction([onClick](brls::View*) {
            onClick();
            return true;
        });
    }
    tap(box);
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
