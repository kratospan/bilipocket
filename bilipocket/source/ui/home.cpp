#include "ui/home.hpp"

#include <borealis.hpp>
#include <cstdio>
#include <string>

#include "bilibili.h"
#include "bilibili/result/home_result.h"
#include "utils/image_helper.hpp"

using namespace brls;

namespace bp {

static std::string fmtCount(int v) {
    char buf[32];
    if (v >= 100000000)
        snprintf(buf, sizeof(buf), "%.1f亿", v / 100000000.0);
    else if (v >= 10000)
        snprintf(buf, sizeof(buf), "%.1f万", v / 10000.0);
    else
        snprintf(buf, sizeof(buf), "%d", v);
    return std::string(buf);
}

// UTF-8 安全截断（按字符数）
static std::string clip(const std::string& s, size_t chars) {
    size_t i = 0, n = 0;
    while (i < s.size() && n < chars) {
        unsigned char c = s[i];
        i += (c < 0x80) ? 1 : ((c >> 5) == 0x6 ? 2 : ((c >> 4) == 0xE ? 3 : 4));
        n++;
    }
    if (i >= s.size()) return s;
    return s.substr(0, i) + "…";
}

static Box* makeCard(const std::string& title, const std::string& meta, const std::string& cover) {
    auto* card = new Box(Axis::COLUMN);
    card->setWidthPercentage(23.5);
    card->setMarginBottom(18);

    auto* img = new Image();
    img->setWidthPercentage(100);
    img->setHeight(146);
    img->setCornerRadius(10);
    img->setBackgroundColor(nvgRGB(0x2E, 0x2F, 0x33));
    if (!cover.empty()) ImageHelper::with(img)->load(cover + ImageHelper::h_ext);
    card->addView(img);

    auto* t = new Label();
    t->setText(clip(title, 20));
    t->setFontSize(15);
    t->setTextColor(nvgRGB(0xE7, 0xE7, 0xE9));
    t->setSingleLine(true);
    t->setWidthPercentage(100);
    t->setMarginTop(8);
    card->addView(t);

    auto* m = new Label();
    m->setText(clip(meta, 24));
    m->setFontSize(12);
    m->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    m->setSingleLine(true);
    m->setWidthPercentage(100);
    m->setMarginTop(3);
    card->addView(m);

    return card;
}

static Box* railItem(const std::string& name, bool active) {
    auto* item = new Box(Axis::COLUMN);
    item->setWidthPercentage(100);
    item->setHeight(74);
    item->setAlignItems(AlignItems::CENTER);
    item->setJustifyContent(JustifyContent::CENTER);

    auto* dot = new Box();
    dot->setWidth(22);
    dot->setHeight(22);
    dot->setCornerRadius(6);
    dot->setBackgroundColor(active ? nvgRGB(0xFB, 0x72, 0x99) : nvgRGB(0x94, 0x99, 0xA0));
    item->addView(dot);

    auto* label = new Label();
    label->setText(name);
    label->setFontSize(12);
    label->setTextColor(active ? nvgRGB(0xFB, 0x72, 0x99) : nvgRGB(0x94, 0x99, 0xA0));
    label->setMarginTop(6);
    item->addView(label);
    return item;
}

static Box* circleButton() {
    auto* b = new Box();
    b->setWidth(42);
    b->setHeight(42);
    b->setCornerRadius(21);
    b->setBackgroundColor(nvgRGB(0x1F, 0x20, 0x22));
    b->setMarginLeft(12);
    return b;
}

View* HomeActivity::createContentView() {
    auto* root = new Box(Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setBackgroundColor(nvgRGB(0x17, 0x18, 0x1A));

    // ===== 顶栏：播放字标 + 搜索条 + 登录 + 三个圆形按钮 =====
    auto* header = new Box(Axis::ROW);
    header->setWidthPercentage(100);
    header->setHeight(88);
    header->setAlignItems(AlignItems::CENTER);
    header->setPaddingLeft(22);
    header->setPaddingRight(22);

    auto* brand = new Label();
    brand->setText("播放");
    brand->setFontSize(26);
    brand->setTextColor(nvgRGB(0xFF, 0xFF, 0xFF));
    header->addView(brand);

    auto* search = new Box(Axis::ROW);
    search->setWidth(400);
    search->setHeight(44);
    search->setCornerRadius(22);
    search->setBackgroundColor(nvgRGB(0x1F, 0x20, 0x22));
    search->setAlignItems(AlignItems::CENTER);
    search->setPaddingLeft(20);
    search->setMarginLeft(24);
    auto* ph = new Label();
    ph->setText("搜索视频 · UP主");
    ph->setFontSize(16);
    ph->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    search->addView(ph);
    header->addView(search);

    auto* spacer = new Box();
    spacer->setGrow(1);
    header->addView(spacer);

    auto* login = new Box();
    login->setWidth(86);
    login->setHeight(44);
    login->setCornerRadius(22);
    login->setBackgroundColor(nvgRGB(0xFB, 0x72, 0x99));
    login->setJustifyContent(JustifyContent::CENTER);
    login->setAlignItems(AlignItems::CENTER);
    auto* loginText = new Label();
    loginText->setText("登录");
    loginText->setFontSize(16);
    loginText->setTextColor(nvgRGB(0xFF, 0xFF, 0xFF));
    login->addView(loginText);
    header->addView(login);

    for (int i = 0; i < 3; i++) header->addView(circleButton());
    root->addView(header);

    // ===== 主体：左侧导航 + 内容区 =====
    auto* body = new Box(Axis::ROW);
    body->setWidthPercentage(100);
    body->setGrow(1);

    auto* rail = new Box(Axis::COLUMN);
    rail->setWidth(92);
    rail->setHeightPercentage(100);
    rail->setPaddingTop(20);
    const char* names[] = {"推荐", "分区", "动态", "收藏", "我的"};
    for (int i = 0; i < 5; i++) rail->addView(railItem(names[i], i == 0));
    body->addView(rail);

    auto* scroll = new ScrollingFrame();
    scroll->setGrow(1);
    scroll->setHeightPercentage(100);

    listBox = new Box(Axis::COLUMN);
    listBox->setWidthPercentage(100);
    listBox->setPaddingTop(16);
    listBox->setPaddingLeft(8);
    listBox->setPaddingRight(16);

    statusLabel = new Label();
    statusLabel->setText("正在加载推荐…");
    statusLabel->setFontSize(16);
    statusLabel->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    statusLabel->setMarginTop(8);
    listBox->addView(statusLabel);

    scroll->setContentView(listBox);
    body->addView(scroll);
    root->addView(body);

    if (!requested) {
        requested = true;
        loadRecommend();
    }
    return root;
}

void HomeActivity::loadRecommend() {
    // wiliwili 底座自带接口：首页推荐流
    BilibiliClient::get_recommend(
        1, 24, 0, "V1", 3, 4,
        [this](const bilibili::RecommendVideoListResultWrapper& result) {
            brls::sync([this, result]() {
                if (!listBox) return;
                listBox->clearViews();
                statusLabel = nullptr;

                auto* row = new Box(Axis::ROW);
                row->setWidthPercentage(100);
                row->setJustifyContent(JustifyContent::SPACE_BETWEEN);
                int col = 0;
                for (auto& v : result.item) {
                    row->addView(makeCard(v.title, v.owner.name + " · " + fmtCount(v.stat.view) + " 播放", v.pic));
                    if (++col == 4) {
                        listBox->addView(row);
                        row = new Box(Axis::ROW);
                        row->setWidthPercentage(100);
                        row->setJustifyContent(JustifyContent::SPACE_BETWEEN);
                        col = 0;
                    }
                }
                if (col > 0) listBox->addView(row);
            });
        },
        [this](BILI_ERR) {
            brls::sync([this, error]() {
                if (!listBox) return;
                if (statusLabel)
                    statusLabel->setText("推荐加载失败：" + error);
                else {
                    auto* l = new Label();
                    l->setText("推荐加载失败：" + error);
                    l->setFontSize(16);
                    l->setTextColor(nvgRGB(0xFB, 0x72, 0x99));
                    listBox->addView(l);
                }
            });
        });
}

}  // namespace bp
