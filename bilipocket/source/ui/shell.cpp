#include "ui/shell.hpp"

#include <borealis.hpp>
#include <string>

#include "ui/pages.hpp"
#include "utils/image_helper.hpp"
#include "activity/player_activity.hpp"

using namespace brls;

namespace bp {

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

void openPlayer(const std::string& bvid) {
    if (bvid.empty()) return;
    Application::pushActivity(new PlayerActivity(bvid));
}

static void openPage(int index) {
    switch (index) {
        case 0: Application::pushActivity(new HomeActivity()); break;
        case 1: Application::pushActivity(new PartitionActivity()); break;
        case 2: Application::pushActivity(new DynamicActivity()); break;
        case 3: Application::pushActivity(new FavoritesActivity()); break;
        case 4: Application::pushActivity(new MeActivity()); break;
        default: break;
    }
}

static Box* railItem(const std::string& name, bool active, int index) {
    auto* item = new Box(Axis::COLUMN);
    item->setWidthPercentage(100);
    item->setHeight(72);
    item->setCornerRadius(12);
    item->setAlignItems(AlignItems::CENTER);
    item->setJustifyContent(JustifyContent::CENTER);
    item->setFocusable(true);

    auto* dot = new Box();
    dot->setWidth(20);
    dot->setHeight(20);
    dot->setCornerRadius(6);
    dot->setBackgroundColor(active ? nvgRGB(0xFB, 0x72, 0x99) : nvgRGB(0x94, 0x99, 0xA0));
    item->addView(dot);

    auto* label = new Label();
    label->setText(name);
    label->setFontSize(12);
    label->setTextColor(active ? nvgRGB(0xFB, 0x72, 0x99) : nvgRGB(0x94, 0x99, 0xA0));
    label->setMarginTop(5);
    item->addView(label);

    if (!active) {
        item->registerClickAction([index](View*) {
            openPage(index);
            return true;
        });
    }
    return item;
}

brls::View* makeShell(int active, brls::View* content) {
    auto* root = new Box(Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setBackgroundColor(nvgRGB(0x17, 0x18, 0x1A));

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
    search->setFocusable(true);
    auto* ph = new Label();
    ph->setText("搜索视频 · UP主");
    ph->setFontSize(16);
    ph->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    search->addView(ph);
    search->registerClickAction([](View*) {
        Application::pushActivity(new bp::SearchActivity());
        return true;
    });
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
    login->setFocusable(true);
    auto* loginText = new Label();
    loginText->setText("登录");
    loginText->setFontSize(16);
    loginText->setTextColor(nvgRGB(0xFF, 0xFF, 0xFF));
    login->addView(loginText);
    login->registerClickAction([](View*) {
        Application::pushActivity(new bp::MeActivity());
        return true;
    });
    header->addView(login);

    for (int i = 0; i < 3; i++) {
        auto* circle = new Box();
        circle->setWidth(42);
        circle->setHeight(42);
        circle->setCornerRadius(21);
        circle->setBackgroundColor(nvgRGB(0x1F, 0x20, 0x22));
        circle->setMarginLeft(12);
        header->addView(circle);
    }
    root->addView(header);

    auto* body = new Box(Axis::ROW);
    body->setWidthPercentage(100);
    body->setGrow(1);

    auto* rail = new Box(Axis::COLUMN);
    rail->setWidth(92);
    rail->setHeightPercentage(100);
    rail->setPaddingTop(16);
    rail->setPaddingLeft(8);
    rail->setPaddingRight(8);
    const char* names[] = {"推荐", "分区", "动态", "收藏", "我的"};
    for (int i = 0; i < 5; i++) rail->addView(railItem(names[i], i == active, i));
    body->addView(rail);

    auto* contentBox = new Box(Axis::COLUMN);
    contentBox->setGrow(1);
    contentBox->setHeightPercentage(100);
    contentBox->addView(content);
    body->addView(contentBox);

    root->addView(body);
    return root;
}

brls::View* makeVideoCard(const std::string& cover, const std::string& title,
                          const std::string& sub, const std::string& bvid) {
    auto* card = new Box(Axis::COLUMN);
    card->setWidthPercentage(23.5);
    card->setMarginBottom(18);
    card->setFocusable(true);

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
    m->setText(clip(sub, 24));
    m->setFontSize(12);
    m->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    m->setSingleLine(true);
    m->setWidthPercentage(100);
    m->setMarginTop(3);
    card->addView(m);

    std::string b = bvid;
    card->registerClickAction([b](View*) {
        openPlayer(b);
        return true;
    });
    return card;
}

brls::View* makeVideoRow(const std::string& cover, const std::string& title,
                         const std::string& sub, const std::string& bvid) {
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setHeight(96);
    row->setCornerRadius(12);
    row->setBackgroundColor(nvgRGB(0x23, 0x24, 0x27));
    row->setMarginBottom(10);
    row->setAlignItems(AlignItems::CENTER);
    row->setPaddingLeft(14);
    row->setPaddingRight(16);
    row->setFocusable(true);

    auto* img = new Image();
    img->setWidth(128);
    img->setHeight(72);
    img->setCornerRadius(8);
    img->setBackgroundColor(nvgRGB(0x2E, 0x2F, 0x33));
    if (!cover.empty()) ImageHelper::with(img)->load(cover + ImageHelper::h_ext);
    row->addView(img);

    auto* col = new Box(Axis::COLUMN);
    col->setGrow(1);
    col->setMarginLeft(16);
    auto* t = new Label();
    t->setText(clip(title, 26));
    t->setFontSize(16);
    t->setTextColor(nvgRGB(0xE7, 0xE7, 0xE9));
    t->setSingleLine(true);
    t->setWidthPercentage(100);
    col->addView(t);
    auto* s = new Label();
    s->setText(clip(sub, 30));
    s->setFontSize(13);
    s->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    s->setSingleLine(true);
    s->setWidthPercentage(100);
    s->setMarginTop(6);
    col->addView(s);
    row->addView(col);

    std::string b = bvid;
    row->registerClickAction([b](View*) {
        openPlayer(b);
        return true;
    });
    return row;
}

brls::View* makeScrollingGrid(brls::Box** gridOut) {
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* grid = new Box(Axis::COLUMN);
    grid->setWidthPercentage(100);
    grid->setPaddingTop(16);
    grid->setPaddingLeft(8);
    grid->setPaddingRight(16);
    scroll->setContentView(grid);
    if (gridOut) *gridOut = grid;
    return scroll;
}

brls::View* makeScrollingList(brls::Box** listOut) {
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* list = new Box(Axis::COLUMN);
    list->setWidthPercentage(100);
    list->setPaddingTop(16);
    list->setPaddingLeft(12);
    list->setPaddingRight(16);
    scroll->setContentView(list);
    if (listOut) *listOut = list;
    return scroll;
}

}  // namespace bp
