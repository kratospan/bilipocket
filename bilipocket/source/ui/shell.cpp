#include "ui/shell.hpp"

#include <borealis/core/thread.hpp>
#include <string>

#include "activity/player_activity.hpp"
#include "activity/setting_activity.hpp"
#include "ui/pages.hpp"
#include "ui/ui_kit.hpp"
#include "utils/image_helper.hpp"

using namespace brls;

namespace bp {

static Label* g_loginLabel = nullptr;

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
        case 5: Application::pushActivity(new SettingActivity()); break;
        default: break;
    }
}

void refreshLoginButton() {
    if (!g_loginLabel) return;
    if (loggedIn()) {
        auto& n = cachedUserName();
        g_loginLabel->setText(n.empty() ? "我的" : clip(n, 8));
        g_loginLabel->setTextColor(palette::text);
    } else {
        g_loginLabel->setText("登录");
        g_loginLabel->setTextColor(nvgRGB(0xFF, 0xFF, 0xFF));
    }
}

// 侧栏单项：真图标 + 文字，选中项给粉色底与粉字
static View* railItem(const char* name, const char* iconRes, const char* iconActiveRes, bool active, int index) {
    auto* item = new Box(Axis::COLUMN);
    item->setWidthPercentage(100);
    item->setHeight(74);
    item->setCornerRadius(12);
    item->setMarginBottom(4);
    item->setAlignItems(AlignItems::CENTER);
    item->setJustifyContent(JustifyContent::CENTER);
    item->setFocusable(true);
    if (active) item->setBackgroundColor(nvgRGBA(0xFB, 0x72, 0x99, 30));

    item->addView(icon(active ? iconActiveRes : iconRes, 26));

    auto* label = new Label();
    label->setText(name);
    label->setFontSize(13);
    label->setTextColor(active ? palette::brand : palette::textWeak);
    label->setMarginTop(8);
    item->addView(label);

    if (!active) {
        item->registerClickAction([index](View*) {
            openPage(index);
            return true;
        });
    }
    return item;
}

brls::View* makeShell(int active, brls::View* content, const std::string& pageTitle) {
    auto* root = new Box(Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setBackgroundColor(palette::bg);

    auto* header = new Box(Axis::ROW);
    header->setWidthPercentage(100);
    header->setHeight(84);
    header->setAlignItems(AlignItems::CENTER);
    header->setPaddingLeft(20);
    header->setPaddingRight(20);

    // 品牌：播放图标 + 当前页面标题（不再是写死的“播放”）
    auto* brand = new Box(Axis::ROW);
    brand->setAlignItems(AlignItems::CENTER);
    brand->addView(icon("svg/play-circle-video.svg", 28));
    auto* title = new Label();
    static const char* titles[] = {"推荐", "分区", "动态", "收藏", "我的", "设置"};
    std::string t = pageTitle;
    if (t.empty()) t = (active >= 0 && active < 6) ? titles[active] : "搜索";
    title->setText(t);
    title->setFontSize(24);
    title->setTextColor(palette::text);
    title->setMarginLeft(10);
    brand->addView(title);
    header->addView(brand);

    auto* search = new Box(Axis::ROW);
    search->setWidth(340);
    search->setHeight(42);
    search->setCornerRadius(21);
    search->setBackgroundColor(palette::chip);
    search->setAlignItems(AlignItems::CENTER);
    search->setPaddingLeft(16);
    search->setMarginLeft(22);
    search->setFocusable(true);
    search->addView(icon("svg/header-search.svg", 18));
    auto* ph = new Label();
    ph->setText("搜索视频 · UP主");
    ph->setFontSize(15);
    ph->setTextColor(palette::textWeak);
    ph->setMarginLeft(10);
    search->addView(ph);
    search->registerClickAction([](View*) {
        Application::pushActivity(new bp::SearchActivity());
        return true;
    });
    header->addView(search);

    auto* spacer = new Box();
    spacer->setGrow(1);
    header->addView(spacer);

    // 登录 / 账号：已登录直接显示昵称，不再假装未登录
    auto* login = new Box();
    login->setWidth(110);
    login->setHeight(42);
    login->setCornerRadius(21);
    login->setJustifyContent(JustifyContent::CENTER);
    login->setAlignItems(AlignItems::CENTER);
    login->setFocusable(true);
    auto* loginText = new Label();
    loginText->setFontSize(15);
    login->addView(loginText);
    g_loginLabel = loginText;
    bool logged    = loggedIn();
    login->setBackgroundColor(logged ? palette::chip : palette::brand);
    refreshLoginButton();
    if (logged && cachedUserName().empty()) {
        refreshLogin([](const std::string&) { refreshLoginButton(); });
    }
    login->registerClickAction([](View*) {
        Application::pushActivity(new bp::MeActivity());
        return true;
    });
    header->addView(login);

    // 三个圆钮：搜索 / 历史 / 设置（之前是空 Box，选不到也点不了）
    auto* btnSearch = iconButton("svg/header-search.svg", 42, []() {
        Application::pushActivity(new bp::SearchActivity());
    });
    btnSearch->setMarginLeft(12);
    header->addView(btnSearch);

    auto* btnHistory = iconButton("svg/widget-history.svg", 42, []() {
        Application::pushActivity(new bp::HistoryActivity());
    });
    btnHistory->setMarginLeft(12);
    header->addView(btnHistory);

    auto* btnSetting = iconButton("svg/ico-setting.svg", 42, []() {
        Application::pushActivity(new SettingActivity());
    });
    btnSetting->setMarginLeft(12);
    header->addView(btnSetting);

    root->addView(header);

    auto* body = new Box(Axis::ROW);
    body->setWidthPercentage(100);
    body->setGrow(1);

    auto* rail = new Box(Axis::COLUMN);
    rail->setWidth(94);
    rail->setHeightPercentage(100);
    rail->setPaddingTop(6);
    rail->setPaddingLeft(7);
    rail->setPaddingRight(7);
    View* activeItem  = nullptr;
    View* item0 = railItem("推荐", "svg/ico-home.svg", "svg/ico-home-activate.svg", active == 0, 0);
    if (active == 0) activeItem = item0;
    rail->addView(item0);
    const char* itemNames[] = {"分区", "动态", "收藏", "我的", "设置"};
    const char* itemIcons[] = {"svg/ico-space.svg", "svg/ico-dynamic.svg", "svg/ico-inbox.svg",
                               "svg/ico-mine.svg", "svg/ico-setting.svg"};
    const char* itemActive[] = {"svg/ico-space-activate.svg", "svg/ico-dynamic-activate.svg",
                                "svg/ico-inbox-activate.svg", "svg/ico-mine-activate.svg",
                                "svg/ico-setting-activate.svg"};
    for (int i = 0; i < 5; i++) {
        View* it = railItem(itemNames[i], itemIcons[i], itemActive[i], active == i + 1, i + 1);
        if (active == i + 1) activeItem = it;
        rail->addView(it);
    }
    body->addView(rail);

    auto* contentBox = new Box(Axis::COLUMN);
    contentBox->setGrow(1);
    contentBox->setHeightPercentage(100);
    contentBox->addView(content);
    body->addView(contentBox);

    root->addView(body);

    // 首屏焦点不再落在顶栏搜索框：交给当前导航项（与 wiliwili 的 Tab 行为一致）
    if (!activeItem) activeItem = item0;
    Threading::delay(60, [activeItem, search]() {
        View* cur = Application::getCurrentFocus();
        if (cur == nullptr || cur == search) Application::giveFocus(activeItem);
    });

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
    img->setBackgroundColor(palette::line);
    if (!cover.empty()) ImageHelper::with(img)->load(cover + ImageHelper::h_ext);
    card->addView(img);

    auto* t = new Label();
    t->setText(clip(title, 18));
    t->setFontSize(15);
    t->setTextColor(palette::text);
    t->setSingleLine(true);
    t->setWidthPercentage(100);
    t->setMarginTop(8);
    card->addView(t);

    auto* m = new Label();
    m->setText(clip(sub, 22));
    m->setFontSize(12);
    m->setTextColor(palette::textWeak);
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
    row->setBackgroundColor(palette::card);
    row->setMarginBottom(10);
    row->setAlignItems(AlignItems::CENTER);
    row->setPaddingLeft(14);
    row->setPaddingRight(16);
    row->setFocusable(true);

    auto* img = new Image();
    img->setWidth(128);
    img->setHeight(72);
    img->setCornerRadius(8);
    img->setBackgroundColor(palette::line);
    if (!cover.empty()) ImageHelper::with(img)->load(cover + ImageHelper::h_ext);
    row->addView(img);

    auto* col = new Box(Axis::COLUMN);
    col->setGrow(1);
    col->setMarginLeft(16);
    auto* t = new Label();
    t->setText(clip(title, 26));
    t->setFontSize(16);
    t->setTextColor(palette::text);
    t->setSingleLine(true);
    t->setWidthPercentage(100);
    col->addView(t);
    auto* s = new Label();
    s->setText(clip(sub, 30));
    s->setFontSize(13);
    s->setTextColor(palette::textWeak);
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
