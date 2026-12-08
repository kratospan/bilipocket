#include "ui/shell.hpp"

#include <borealis/core/thread.hpp>
#include <cmath>
#include <ctime>
#include <string>

#include "activity/player_activity.hpp"
#include "ui/pages.hpp"
#include "ui/settings.hpp"
#include "ui/ui_kit.hpp"
#include "utils/image_helper.hpp"

using namespace brls;

namespace bp {

static Label* g_loginLabel = nullptr;
static bool g_loginFocused = false;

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
        case 5: Application::pushActivity(new SettingsActivity()); break;
        default: break;
    }
}

void reloadPages() {
    Application::giveFocus(nullptr);
    auto stack = Application::getActivitiesStack();
    for (auto* a : stack) {
        if (auto* p = dynamic_cast<Page*>(a)) p->reloadContent();
    }
    Threading::delay(150, []() {
        auto stack = Application::getActivitiesStack();
        if (stack.empty()) return;
        View* v = stack.back()->getContentView();
        if (v) Application::giveFocus(v->getDefaultFocus());
    });
}

void togglePortrait() {
    setPortraitMode(!portraitMode());
    Threading::delay(80, []() { reloadPages(); });
}

void refreshLoginButton() {
    if (!g_loginLabel) return;
    if (loggedIn()) {
        auto& n = cachedUserName();
        g_loginLabel->setText(n.empty() ? "我的" : clip(n, 8));
        g_loginLabel->setTextColor(g_loginFocused ? palette::brand : palette::text);
    } else {
        g_loginLabel->setText("登录");
        g_loginLabel->setTextColor(g_loginFocused ? palette::brand : palette::text);
    }
}

static const char* pageIconRes(int active, const std::string& title) {
    if (title == "搜索") return "svg/header-search.svg";
    if (title == "历史记录") return "svg/widget-history.svg";
    switch (active) {
        case 0: return "svg/ico-home.svg";
        case 1: return "svg/ico-space.svg";
        case 2: return "svg/ico-dynamic.svg";
        case 3: return "svg/ico-inbox.svg";
        case 4: return "svg/ico-mine.svg";
        case 5: return "svg/ico-setting.svg";
        default: return "svg/header-search.svg";
    }
}

// 侧栏单项：选中只留粉字 + 粉图标 + 一圈粉边，不铺底色
static View* railItem(const char* name, const char* iconRes, const char* iconActiveRes, bool active, int index) {
    auto* item = new Box(Axis::COLUMN);
    item->setWidthPercentage(100);
    item->setHeight(S(66));
    item->setCornerRadius(S(12));
    item->setMarginBottom(S(6));
    item->setAlignItems(AlignItems::CENTER);
    item->setJustifyContent(JustifyContent::CENTER);
    item->setFocusable(true);
    focusBorder(item);
    item->setHighlightCornerRadius(S(12));

    item->addView(icon(active ? iconActiveRes : iconRes, 24));

    auto* label = new Label();
    label->setText(name);
    label->setFontSize(S(13));
    label->setTextColor(active ? palette::brand : palette::textDim);
    label->setMarginTop(S(6));
    item->addView(label);

    if (!active) {
        click(item, [index]() { openPage(index); });
    } else {
        tap(item);
    }
    return item;
}

// ===== 底部状态栏：按键提示 + 时间 + WiFi + 电量 =====
class FooterBar : public Box {
public:
    FooterBar() {
        setWidthPercentage(100);
        setHeight(S(38));
        setAlignItems(AlignItems::CENTER);
        setPaddingLeft(S(18));
        setPaddingRight(S(18));

        hints = new Label();
        hints->setFontSize(S(12));
        hints->setTextColor(palette::textDim);
        addView(hints);

        auto* spacer = new Box();
        spacer->setGrow(1);
        addView(spacer);

        timeLabel = new Label();
        timeLabel->setFontSize(S(12));
        timeLabel->setTextColor(palette::textDim);
        addView(timeLabel);

        wifiLabel = new Label();
        wifiLabel->setFontSize(S(12));
        wifiLabel->setTextColor(palette::textDim);
        wifiLabel->setMarginLeft(S(16));
        addView(wifiLabel);

        battLabel = new Label();
        battLabel->setFontSize(S(12));
        battLabel->setTextColor(palette::textDim);
        battLabel->setMarginLeft(S(12));
        addView(battLabel);

        refresh();
    }

    void setHint(const std::string& t) {
        if (hints) hints->setText(t);
    }

    void refresh() {
        char buf[16];
        std::time_t t = std::time(nullptr);
        std::tm tm{};
        localtime_r(&t, &tm);
        std::strftime(buf, sizeof(buf), "%H:%M", &tm);
        if (timeLabel) timeLabel->setText(buf);

        auto* p = Application::getPlatform();
        if (wifiLabel) {
            if (p->hasWirelessConnection()) {
                int lv = p->getWirelessLevel();
                wifiLabel->setText("WiFi " + std::to_string(lv > 0 ? lv : 1) + "/3");
            } else {
                wifiLabel->setText("WiFi 关");
            }
        }
        if (battLabel) battLabel->setText(std::to_string(p->getBatteryLevel()) + "%");
    }

    void draw(NVGcontext* vg, float x, float y, float w, float h, Style style, FrameContext* ctx) override {
        Box::draw(vg, x, y, w, h, style, ctx);
        float bw = S(24), bh = S(12);
        float bx = x + w - S(18) - bw, by = y + (h - bh) * 0.5f;
        int lv = Application::getPlatform()->getBatteryLevel();
        NVGcolor c = lv <= 20 ? nvgRGB(0xFF, 0x5C, 0x5C) : palette::textDim;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, bx, by, bw, bh, S(2));
        nvgStrokeWidth(vg, S(1));
        nvgStrokeColor(vg, c);
        nvgStroke(vg);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, bx + bw, by + bh * 0.3f, S(2), bh * 0.4f, S(1));
        nvgFillColor(vg, c);
        nvgFill(vg);
        float fillW = (bw - S(4)) * (lv / 100.0f);
        if (fillW > 0) {
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx + S(2), by + S(2), fillW, bh - S(4), S(1));
            nvgFillColor(vg, c);
            nvgFill(vg);
        }
    }

private:
    Label* hints     = nullptr;
    Label* timeLabel = nullptr;
    Label* wifiLabel = nullptr;
    Label* battLabel = nullptr;
};

// 搜索条：聚焦只换描边与文字色，圆角不动
static View* searchPill(float width, float height) {
    auto* box = new FocusBox();
    box->setAxis(Axis::ROW);
    box->setWidth(S(width));
    box->setHeight(S(height));
    box->setCornerRadius(S(height) * 0.5f);
    box->setBackgroundColor(palette::card2);
    box->setAlignItems(AlignItems::CENTER);
    box->setPaddingLeft(S(16));
    box->setFocusable(true);
    focusBorder(box);
    box->setHighlightCornerRadius(S(height) * 0.5f);

    auto* ic = icon("svg/header-search.svg", 17);
    box->addView(ic);
    auto* ph = new Label();
    ph->setText("搜索视频 · UP主");
    ph->setFontSize(S(14));
    ph->setTextColor(palette::textDim);
    ph->setMarginLeft(S(10));
    box->addView(ph);
    box->onFocusChange = [box, ic, ph](bool on) {
        box->removeView(ic, false);
        box->addView(on ? iconC("svg/header-search.svg", 17, palette::brand)
                        : icon("svg/header-search.svg", 17), 0);
        ph->setTextColor(on ? palette::brand : palette::textDim);
        ph->setAlpha(1.0f);
    };
    click(box, []() { Application::pushActivity(new SearchActivity()); });
    return box;
}

// 登录按钮：聚焦时底色贴近页面底色、文字主题粉，圆角不变
static View* loginPill() {
    bool logged = loggedIn();
    auto* login = new FocusBox();
    login->setWidth(S(104));
    login->setHeight(S(38));
    login->setCornerRadius(S(19));
    login->setJustifyContent(JustifyContent::CENTER);
    login->setAlignItems(AlignItems::CENTER);
    login->setFocusable(true);
    login->setBackgroundColor(logged ? palette::card2 : palette::brand);
    login->setHighlightCornerRadius(S(19));
    focusBorder(login);

    auto* label = new Label();
    label->setFontSize(S(14));
    login->addView(label);
    g_loginLabel = label;
    g_loginFocused = false;
    refreshLoginButton();
    if (!logged) label->setTextColor(nvgRGB(0xFF, 0xFF, 0xFF));

    login->onFocusChange = [login, label, logged](bool on) {
        g_loginFocused = on;
        login->setBackgroundColor(on ? palette::nearBg : (logged ? palette::card2 : palette::brand));
        if (!logged) label->setTextColor(on ? palette::brand : nvgRGB(0xFF, 0xFF, 0xFF));
        else if (g_loginLabel) g_loginLabel->setTextColor(on ? palette::brand : palette::text);
    };
    click(login, []() { Application::pushActivity(new MeActivity()); });
    return login;
}

static View* iconButtonPink(const char* res, float size, std::function<void()> fn) {
    return iconButton(res, size, fn, palette::card);
}

static View* buildHeader(int active, const std::string& title) {
    auto* header = new Box(Axis::ROW);
    header->setWidthPercentage(100);
    header->setHeight(S(80));
    header->setAlignItems(AlignItems::CENTER);
    header->setPaddingLeft(S(20));
    header->setPaddingRight(S(20));
    header->setPaddingTop(S(6));

    header->addView(iconC(pageIconRes(active, title), 26, palette::brand));
    auto* t = new Label();
    t->setText(title);
    t->setFontSize(S(23));
    t->setTextColor(palette::text);
    t->setMarginLeft(S(10));
    header->addView(t);

    auto* search = searchPill(300, 40);
    search->setMarginLeft(S(26));
    header->addView(search);

    auto* spacer = new Box();
    spacer->setGrow(1);
    header->addView(spacer);

    auto* login = loginPill();
    header->addView(login);

    auto* hist = iconButtonPink("svg/widget-history.svg", 38, []() {
        Application::pushActivity(new bp::HistoryActivity());
    });
    hist->setMarginLeft(S(12));
    header->addView(hist);

    auto* rot = new FocusBox();
    rot->setAxis(Axis::ROW);
    rot->setWidth(S(96));
    rot->setHeight(S(38));
    rot->setCornerRadius(S(19));
    rot->setBackgroundColor(palette::card2);
    rot->setJustifyContent(JustifyContent::CENTER);
    rot->setAlignItems(AlignItems::CENTER);
    rot->setMarginLeft(S(12));
    rot->setFocusable(true);
    rot->setHighlightCornerRadius(S(19));
    focusBorder(rot);
    auto* rl = new Label();
    rl->setText("切到竖屏");
    rl->setFontSize(S(13));
    rl->setTextColor(palette::textWeak);
    rot->addView(rl);
    rot->onFocusChange = [rl](bool on) { rl->setTextColor(on ? palette::brand : palette::textWeak); };
    click(rot, []() { togglePortrait(); });
    header->addView(rot);

    return header;
}

static View* buildPortraitTabbar(int active) {
    auto* bar = new Box(Axis::ROW);
    bar->setWidthPercentage(100);
    bar->setHeight(P(118));
    bar->setAlignItems(AlignItems::CENTER);
    bar->setJustifyContent(JustifyContent::SPACE_AROUND);
    bar->setBackgroundColor(nvgRGBA(0x10, 0x11, 0x14, 235));

    struct Item { const char* name; const char* res; const char* on; int idx; };
    const Item items[] = {{"推荐", "svg/ico-home.svg", "svg/ico-home-activate.svg", 0},
                          {"分区", "svg/ico-space.svg", "svg/ico-space-activate.svg", 1},
                          {"动态", "svg/ico-dynamic.svg", "svg/ico-dynamic-activate.svg", 2},
                          {"我的", "svg/ico-mine.svg", "svg/ico-mine-activate.svg", 4}};

    for (auto& it : items) {
        bool on = (active == it.idx);
        auto* cell = new Box(Axis::COLUMN);
        cell->setWidth(P(140));
        cell->setHeight(P(96));
        cell->setAlignItems(AlignItems::CENTER);
        cell->setJustifyContent(JustifyContent::CENTER);
        cell->setCornerRadius(P(18));
        cell->setFocusable(true);
        focusBorder(cell);
        cell->setHighlightCornerRadius(P(18));

        auto* ic = iconC(on ? it.on : it.res, 26, on ? palette::brand : palette::textDim);
        cell->addView(ic);
        auto* l = new Label();
        l->setText(it.name);
        l->setFontSize(P(19));
        l->setTextColor(on ? palette::brand : palette::textDim);
        l->setMarginTop(P(6));
        cell->addView(l);
        if (!on) {
            int idx = it.idx;
            click(cell, [idx]() { openPage(idx); });
        } else {
            tap(cell);
        }
        bar->addView(cell);
    }
    return bar;
}

static View* buildPortraitHeader(int active, const std::string& title) {
    auto* header = new Box(Axis::ROW);
    header->setWidthPercentage(100);
    header->setHeight(P(96));
    header->setAlignItems(AlignItems::CENTER);
    header->setPaddingLeft(P(34));
    header->setPaddingRight(P(30));
    header->setPaddingTop(P(10));

    auto* t = new Label();
    t->setText(title);
    t->setFontSize(P(32));
    t->setTextColor(palette::text);
    header->addView(t);

    auto* spacer = new Box();
    spacer->setGrow(1);
    header->addView(spacer);

    auto* s = new FocusBox();
    s->setWidth(P(56));
    s->setHeight(P(56));
    s->setCornerRadius(P(28));
    s->setBackgroundColor(palette::card);
    s->setJustifyContent(JustifyContent::CENTER);
    s->setAlignItems(AlignItems::CENTER);
    s->setFocusable(true);
    s->setHighlightCornerRadius(P(28));
    focusBorder(s);
    s->addView(icon("svg/header-search.svg", 22));
    click(s, []() { Application::pushActivity(new SearchActivity()); });
    header->addView(s);

    auto* rot = new FocusBox();
    rot->setWidth(P(56));
    rot->setHeight(P(56));
    rot->setCornerRadius(P(28));
    rot->setBackgroundColor(palette::card);
    rot->setJustifyContent(JustifyContent::CENTER);
    rot->setAlignItems(AlignItems::CENTER);
    rot->setMarginLeft(P(12));
    rot->setFocusable(true);
    rot->setHighlightCornerRadius(P(28));
    focusBorder(rot);
    auto* rl = new Label();
    rl->setText("横");
    rl->setFontSize(P(18));
    rl->setTextColor(palette::textWeak);
    rot->addView(rl);
    rot->onFocusChange = [rl](bool on) { rl->setTextColor(on ? palette::brand : palette::textWeak); };
    click(rot, []() { togglePortrait(); });
    header->addView(rot);

    return header;
}

static std::string defaultTitle(int active, const std::string& pageTitle) {
    static const char* titles[] = {"推荐", "分区", "动态", "收藏", "我的", "设置"};
    if (!pageTitle.empty()) return pageTitle;
    if (active >= 0 && active < 6) return titles[active];
    return "搜索";
}

brls::View* makeShell(int active, brls::View* content, const std::string& pageTitle) {
    auto* root = new Box(Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setBackgroundColor(palette::bg);

    std::string title = defaultTitle(active, pageTitle);

    if (portraitMode()) {
        root->addView(buildPortraitHeader(active, title));

        auto* body = new Box(Axis::COLUMN);
        body->setWidthPercentage(100);
        body->setGrow(1);
        body->addView(content);
        root->addView(body);

        root->addView(buildPortraitTabbar(active));

        Threading::delay(80, [root]() {
            View* cur = Application::getCurrentFocus();
            if (cur == nullptr) {
                View* f = root->getDefaultFocus();
                if (f) Application::giveFocus(f);
            }
        });
        return root;
    }

    root->addView(buildHeader(active, title));

    auto* body = new Box(Axis::ROW);
    body->setWidthPercentage(100);
    body->setGrow(1);

    auto* rail = new Box(Axis::COLUMN);
    rail->setWidth(S(92));
    rail->setHeightPercentage(100);
    rail->setPaddingTop(S(8));
    rail->setPaddingLeft(S(7));
    rail->setPaddingRight(S(7));
    rail->setBackgroundColor(nvgRGBA(0x10, 0x11, 0x14, 140));

    View* activeItem = nullptr;
    const char* names[] = {"推荐", "分区", "动态", "收藏", "我的", "设置"};
    const char* icons[] = {"svg/ico-home.svg", "svg/ico-space.svg", "svg/ico-dynamic.svg",
                           "svg/ico-inbox.svg", "svg/ico-mine.svg", "svg/ico-setting.svg"};
    const char* iconsOn[] = {"svg/ico-home-activate.svg", "svg/ico-space-activate.svg",
                             "svg/ico-dynamic-activate.svg", "svg/ico-inbox-activate.svg",
                             "svg/ico-mine-activate.svg", "svg/ico-setting-activate.svg"};
    for (int i = 0; i < 6; i++) {
        View* it = railItem(names[i], icons[i], iconsOn[i], active == i, i);
        if (active == i) activeItem = it;
        rail->addView(it);
    }
    body->addView(rail);

    auto* contentBox = new Box(Axis::COLUMN);
    contentBox->setGrow(1);
    contentBox->setHeightPercentage(100);
    contentBox->addView(content);
    body->addView(contentBox);

    root->addView(body);

    auto* footer = new FooterBar();
    footer->setHint("Ⓐ 确定    Ⓑ 返回    Ⓧ 切换竖屏   触摸屏可直接点选");
    footer->setBackgroundColor(nvgRGBA(0x0A, 0x0A, 0x0C, 153));
    root->addView(footer);

    if (!activeItem) activeItem = rail->getChildren().front();
    Threading::delay(80, [activeItem]() {
        View* cur = Application::getCurrentFocus();
        if (cur == nullptr) Application::giveFocus(activeItem);
    });

    return root;
}

brls::Box* makeRow() {
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setJustifyContent(JustifyContent::FLEX_START);
    row->setMarginBottom(S(16));
    return row;
}

brls::View* makeVideoCard(const std::string& cover, const std::string& title,
                          const std::string& sub, const std::string& bvid) {
    float pct = cardWidthPct();
    float w   = Application::contentWidth * pct / 100.0f - S(8);
    float h   = w * 0.5625f;

    auto* card = new Box(Axis::COLUMN);
    card->setWidth(w);
    card->setCornerRadius(S(12));
    card->setMarginRight(S(12));
    card->setMarginBottom(S(8));
    card->setFocusable(true);
    focusBorder(card);
    card->setHighlightCornerRadius(S(12));

    auto* img = new Image();
    img->setWidth(w);
    img->setHeight(h);
    img->setCornerRadius(S(12));
    img->setBackgroundColor(palette::line);
    if (!cover.empty()) ImageHelper::with(img)->load(cover + ImageHelper::h_ext);
    card->addView(img);

    auto* t = new Label();
    t->setText(clip(title, portraitMode() ? 22 : 18));
    t->setFontSize(portraitMode() ? P(24) : S(14));
    t->setTextColor(palette::text);
    t->setSingleLine(true);
    t->setWidth(w);
    t->setMarginTop(S(6));
    card->addView(t);

    auto* m = new Label();
    m->setText(clip(sub, 26));
    m->setFontSize(portraitMode() ? P(19) : S(12));
    m->setTextColor(palette::textDim);
    m->setSingleLine(true);
    m->setWidth(w);
    m->setMarginTop(S(2));
    card->addView(m);

    std::string b = bvid;
    click(card, [b]() { openPlayer(b); });
    return card;
}

brls::View* makeVideoRow(const std::string& cover, const std::string& title,
                         const std::string& sub, const std::string& bvid) {
    bool p = portraitMode();
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setHeight(p ? P(150) : S(92));
    row->setCornerRadius(S(12));
    row->setBackgroundColor(palette::card);
    row->setMarginBottom(S(10));
    row->setAlignItems(AlignItems::CENTER);
    row->setPaddingLeft(S(12));
    row->setPaddingRight(S(16));
    row->setFocusable(true);
    focusBorder(row);
    row->setHighlightCornerRadius(S(12));

    auto* img = new Image();
    img->setWidth(p ? P(200) : S(120));
    img->setHeight(p ? P(112) : S(68));
    img->setCornerRadius(S(8));
    img->setBackgroundColor(palette::line);
    if (!cover.empty()) ImageHelper::with(img)->load(cover + ImageHelper::h_ext);
    row->addView(img);

    auto* col = new Box(Axis::COLUMN);
    col->setGrow(1);
    col->setMarginLeft(S(14));
    auto* t = new Label();
    t->setText(clip(title, p ? 20 : 26));
    t->setFontSize(p ? P(22) : S(15));
    t->setTextColor(palette::text);
    t->setSingleLine(true);
    t->setWidthPercentage(100);
    col->addView(t);
    auto* s = new Label();
    s->setText(clip(sub, 30));
    s->setFontSize(p ? P(17) : S(12));
    s->setTextColor(palette::textDim);
    s->setSingleLine(true);
    s->setWidthPercentage(100);
    s->setMarginTop(S(6));
    col->addView(s);
    row->addView(col);

    std::string b = bvid;
    click(row, [b]() { openPlayer(b); });
    return row;
}

brls::View* makeScrollingGrid(brls::Box** gridOut) {
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* grid = new Box(Axis::COLUMN);
    grid->setWidthPercentage(100);
    grid->setPaddingTop(S(14));
    grid->setPaddingLeft(portraitMode() ? P(30) : S(14));
    grid->setPaddingRight(portraitMode() ? P(30) : S(16));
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
    list->setPaddingTop(S(14));
    list->setPaddingLeft(portraitMode() ? P(30) : S(14));
    list->setPaddingRight(portraitMode() ? P(30) : S(16));
    scroll->setContentView(list);
    if (listOut) *listOut = list;
    return scroll;
}

}  // namespace bp
