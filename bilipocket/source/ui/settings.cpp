#include "ui/settings.hpp"

#include <borealis/core/thread.hpp>
#include "ui/shell.hpp"
#include "ui/ui_kit.hpp"

using namespace brls;

namespace bp {

static Label* mk(const std::string& t, float size, NVGcolor c) {
    auto* l = new Label();
    l->setText(t);
    l->setFontSize(size);
    l->setTextColor(c);
    return l;
}

// 设置行：左标题 + 右值；聚焦只换底色（贴近页面底色）与文字主题色
static View* settingRow(const std::string& title, const std::string& value,
                        std::function<void()> onClick = nullptr) {
    auto* row = new FocusBox();
    row->setAxis(Axis::ROW);
    row->setWidthPercentage(100);
    row->setHeight(portraitMode() ? P(96) : S(58));
    row->setCornerRadius(S(10));
    row->setBackgroundColor(palette::card);
    row->setAlignItems(AlignItems::CENTER);
    row->setPaddingLeft(S(18));
    row->setPaddingRight(S(18));
    row->setMarginBottom(S(8));
    row->setFocusable(true);
    focusBorder(row);

    auto* t = mk(title, portraitMode() ? P(21) : S(16), palette::text);
    row->addView(t);
    auto* spacer = new Box();
    spacer->setGrow(1);
    row->addView(spacer);
    auto* v = mk(value, portraitMode() ? P(18) : S(14), palette::textDim);
    row->addView(v);

    row->onFocusChange = [row, t, v](bool on) {
        row->setBackgroundColor(on ? palette::nearBg : palette::card);
        t->setTextColor(on ? palette::brand : palette::text);
        v->setTextColor(on ? palette::brand : palette::textDim);
    };
    if (onClick) click(row, onClick);
    return row;
}

static View* segmented() {
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setMarginBottom(S(12));

    const char* names[] = {"小 1.15×", "默认 1.5×", "大 2.0×"};
    int cur = scaleLevel();
    for (int i = 0; i < 3; i++) {
        bool on = (i == cur);
        auto* seg = new FocusBox();
        seg->setGrow(1);
        seg->setHeight(portraitMode() ? P(84) : S(48));
        seg->setCornerRadius(S(10));
        seg->setJustifyContent(JustifyContent::CENTER);
        seg->setAlignItems(AlignItems::CENTER);
        seg->setMarginRight(i < 2 ? S(8) : 0);
        seg->setFocusable(true);
        seg->setBackgroundColor(on ? palette::nearBg : palette::card);
        focusBorder(seg);

        auto* l = mk(names[i], portraitMode() ? P(19) : S(14), on ? palette::brand : palette::textWeak);
        seg->addView(l);

        int lv = i;
        seg->onFocusChange = [seg, l, on](bool focus) {
            seg->setBackgroundColor((focus || on) ? palette::nearBg : palette::card);
            l->setTextColor((focus || on) ? palette::brand : palette::textWeak);
        };
        click(seg, [lv]() {
            setScaleLevel(lv);
            Threading::delay(60, []() { reloadPages(); });
        });
        row->addView(seg);
    }
    return row;
}

View* SettingsActivity::createContentView() {
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* col = new Box(Axis::COLUMN);
    col->setWidthPercentage(100);
    col->setPaddingTop(S(16));
    col->setPaddingLeft(portraitMode() ? P(34) : S(18));
    col->setPaddingRight(portraitMode() ? P(34) : S(18));
    col->setPaddingBottom(S(24));
    scroll->setContentView(col);

    auto* sec1 = mk("界面缩放", portraitMode() ? P(24) : S(18), palette::text);
    sec1->setMarginBottom(S(10));
    col->addView(sec1);
    col->addView(segmented());

    col->addView(settingRow("横屏 / 竖屏界面", portraitMode() ? "当前：竖屏" : "当前：横屏", []() {
        togglePortrait();
    }));
    col->addView(settingRow("默认清晰度", "1080P"));
    col->addView(settingRow("边下边播", "开 · 缓冲 3 秒"));
    col->addView(settingRow("自动连播", "开 · 播完接相关推荐"));
    col->addView(settingRow("清除图片缓存", "128MB", []() {
        brls::Application::notify("图片缓存已清理");
    }));

    auto* sec2 = mk("关于", portraitMode() ? P(24) : S(18), palette::text);
    sec2->setMarginTop(S(14));
    sec2->setMarginBottom(S(10));
    col->addView(sec2);

    col->addView(settingRow("BiliPocket", "v2.1.1 · Switch 上的第三方 B 站客户端"));
    col->addView(settingRow("技术底座", "wiliwili · 界面层自研"));
    col->addView(settingRow("开源协议", "GPL-3.0", []() {
        auto* box = new Box(Axis::COLUMN);
        box->setWidth(portraitMode() ? P(520) : 420);
        auto* l1 = mk("本应用遵循 GPL-3.0", 15, palette::text);
        box->addView(l1);
        auto* l2 = mk("接口层与播放内核来自开源项目 wiliwili，\n界面层为 BiliPocket 自研实现。", 13, palette::textWeak);
        l2->setMarginTop(10);
        box->addView(l2);
        auto* dlg = new Dialog(box);
        dlg->addButton("知道了", []() {});
        dlg->open();
    }));

    return makeShell(5, scroll, "设置");
}

}  // namespace bp
