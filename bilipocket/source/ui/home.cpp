#include "ui/home.hpp"

#include <borealis/core/application.hpp>
#include <borealis/views/box.hpp>
#include <borealis/views/label.hpp>

using namespace brls;

namespace bp {

static Box* makeCard(const std::string& title, const std::string& meta) {
    auto* card = new Box(Axis::COLUMN);
    card->setWidthPercentage(100);
    card->setHeight(300);
    card->setCornerRadius(14);
    card->setBackgroundColor(nvgRGB(0x23, 0x24, 0x27));
    card->setMarginBottom(18);

    auto* cover = new Box();
    cover->setWidthPercentage(100);
    cover->setHeight(210);
    cover->setCornerRadius(14);
    cover->setBackgroundColor(nvgRGB(0x2E, 0x2F, 0x33));
    card->addView(cover);

    auto* t = new Label();
    t->setText(title);
    t->setFontSize(22);
    t->setTextColor(nvgRGB(0xE7, 0xE7, 0xE9));
    t->setMarginTop(10);
    t->setMarginLeft(14);
    card->addView(t);

    auto* m = new Label();
    m->setText(meta);
    m->setFontSize(17);
    m->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    m->setMarginTop(4);
    m->setMarginLeft(14);
    card->addView(m);
    return card;
}

View* HomeActivity::createContentView() {
    auto* root = new Box(Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setBackgroundColor(nvgRGB(0x17, 0x18, 0x1A));

    // 顶栏
    auto* header = new Box(Axis::ROW);
    header->setWidthPercentage(100);
    header->setHeight(96);
    header->setAlignItems(AlignItems::CENTER);
    header->setPaddingLeft(24);
    header->setPaddingRight(24);

    auto* brand = new Label();
    brand->setText("BiliPocket");
    brand->setFontSize(34);
    brand->setTextColor(nvgRGB(0xFB, 0x72, 0x99));
    header->addView(brand);
    root->addView(header);

    // 内容
    auto* list = new Box(Axis::COLUMN);
    list->setWidthPercentage(100);
    list->setGrow(1);
    list->setPaddingLeft(20);
    list->setPaddingRight(20);
    list->addView(makeCard("新界面骨架跑通了", "BiliPocket · 刚刚"));
    list->addView(makeCard("竖屏信息流占位卡片", "BiliPocket · 1 分钟前"));
    list->addView(makeCard("下一步接 B 站真实数据", "BiliPocket · 3 分钟前"));
    root->addView(list);

    // 底部导航
    auto* nav = new Box(Axis::ROW);
    nav->setWidthPercentage(100);
    nav->setHeight(96);
    nav->setAlignItems(AlignItems::CENTER);
    nav->setJustifyContent(JustifyContent::SPACE_AROUND);
    nav->setBackgroundColor(nvgRGB(0x1E, 0x1F, 0x22));

    const char* items[] = {"首页", "动态", "我的"};
    for (auto* text : items) {
        auto* item = new Label();
        item->setText(text);
        item->setFontSize(20);
        item->setTextColor(nvgRGB(0xFB, 0x72, 0x99));
        nav->addView(item);
    }
    root->addView(nav);
    return root;
}

}  // namespace bp
