#include "ui/pages.hpp"

#include <borealis/core/thread.hpp>
#include <borealis/core/touch/tap_gesture.hpp>

#include "core/api_hub.hpp"
#include "ui/qr_helper.hpp"
#include "ui/shell.hpp"
#include "ui/ui_kit.hpp"
#include "utils/image_helper.hpp"

using namespace brls;

namespace bp {

static Label* mkLabel(const std::string& text, float size, NVGcolor color) {
    auto* l = new Label();
    l->setText(text);
    l->setFontSize(size);
    l->setTextColor(color);
    return l;
}

// 网格填充：按当前档位的列数排卡片
namespace {
struct CardData {
    std::string cover, title, sub, bvid;
};
class GridFiller {
public:
    explicit GridFiller(Box* grid) : grid(grid) {}
    void add(const std::string& cover, const std::string& title, const std::string& sub,
             const std::string& bvid) {
        if (!row || col == 0) {
            row = makeRow();
            grid->addView(row);
            col = 0;
        }
        row->addView(makeVideoCard(cover, title, sub, bvid));
        col++;
        if (col >= gridCols()) col = 0;
    }

private:
    Box* grid;
    Box* row = nullptr;
    int col  = 0;
};
}  // namespace

// ================= 分区宫格 =================
struct Zone {
    const char* name;
    const char* sub;
    int rid;
};

static const Zone kZones[] = {
    {"动画", "综合", 1},      {"番剧", "连载中", 13},   {"国创", "国产动画", 167},
    {"电影", "院线", 23},     {"电视剧", "热播", 11},   {"综艺", "本周", 71},
    {"纪录片", "口碑", 177},  {"游戏", "实况", 4},      {"鬼畜", "热门", 119},
    {"音乐", "原创", 3},      {"舞蹈", "宅舞", 129},     {"科技", "数码", 36},
    {"生活", "日常", 160},    {"美食", "探店", 211},    {"动物", "萌宠", 217},
    {"健身", "跟练", 216},
};

View* PartitionActivity::createContentView() {
    bool p = portraitMode();
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* grid = new Box(Axis::COLUMN);
    grid->setWidthPercentage(100);
    grid->setPaddingTop(S(14));
    grid->setPaddingLeft(p ? P(34) : S(14));
    grid->setPaddingRight(p ? P(34) : S(16));
    scroll->setContentView(grid);

    int cols   = p ? 2 : 4;
    float tile = (Application::contentWidth * (p ? 96.0f : 96.0f) / 100.0f -
                  (p ? P(34) * 2 : S(30))) / cols -
                 (p ? P(12) : S(10));
    Box* row = nullptr;
    for (int i = 0; i < 16; i++) {
        if (i % cols == 0) {
            row = makeRow();
            grid->addView(row);
        }
        auto* cell = new FocusBox();
        cell->setAxis(Axis::ROW);
        cell->setWidth(tile);
        cell->setHeight(p ? P(196) : S(96));
        cell->setCornerRadius(S(14));
        cell->setBackgroundColor(palette::card);
        cell->setAlignItems(AlignItems::CENTER);
        cell->setPaddingLeft(p ? P(22) : S(14));
        cell->setMarginRight(p ? P(12) : S(10));
        cell->setMarginBottom(p ? P(14) : S(10));
        cell->setFocusable(true);
        focusBorder(cell);

        auto* holder = new Box();
        holder->setWidth(p ? P(74) : S(42));
        holder->setHeight(p ? P(74) : S(42));
        holder->setCornerRadius(S(12));
        holder->setBackgroundColor(nvgRGBA(0xFB, 0x72, 0x99, 34));
        holder->setJustifyContent(JustifyContent::CENTER);
        holder->setAlignItems(AlignItems::CENTER);
        auto* ch = mkLabel(std::string(1, (char)kZones[i].name[0]), p ? P(26) : S(17), palette::brand);
        holder->addView(ch);
        cell->addView(holder);

        auto* col = new Box(Axis::COLUMN);
        col->setMarginLeft(p ? P(18) : S(12));
        col->addView(mkLabel(kZones[i].name, p ? P(28) : S(16), palette::text));
        auto* sub = mkLabel(kZones[i].sub, p ? P(19) : S(11), palette::textDim);
        sub->setMarginTop(p ? P(6) : S(2));
        col->addView(sub);
        cell->addView(col);

        int rid             = kZones[i].rid;
        std::string nameStr = kZones[i].name;
        click(cell, [nameStr, rid]() {
            Application::pushActivity(new RegionActivity(nameStr, rid));
        });
        cell->onFocusChange = [cell](bool on) {
            cell->setBackgroundColor(on ? palette::nearBg : palette::card);
        };
        row->addView(cell);
    }

    return makeShell(1, scroll, "分区");
}

// ================= 分区视频流 =================
View* RegionActivity::createContentView() {
    listBox = nullptr;
    status  = nullptr;
    View* scroller = makeScrollingGrid(&listBox);
    status = mkLabel("正在加载「" + name + "」…", portraitMode() ? P(19) : S(15), palette::textWeak);
    listBox->addView(status);
    page    = 1;
    loading = false;
    load(1);
    return makeShell(1, scroller, name);
}

void RegionActivity::load(int pn) {
    if (loading) return;
    loading = true;
    api::regionFeed(rid, pn, [this, pn](const api::RegionVideoList& items) {
        brls::sync([this, items, pn]() {
            if (!listBox) return;
            loading = false;
            if (pn == 1) {
                listBox->clearViews();
                status = nullptr;
            }
            if (items.empty() && pn == 1) {
                status = mkLabel("这个分区暂时没有拿到视频", portraitMode() ? P(19) : S(15), palette::textWeak);
                listBox->addView(status);
                return;
            }
            GridFiller filler(listBox);
            for (auto& v : items) {
                char buf[32];
                snprintf(buf, sizeof(buf), "%.1f 万播放", v.stat.view / 10000.0);
                filler.add(v.pic, v.title, v.owner.name + " · " + buf, v.bvid);
            }
            if (items.size() >= 10) {
                auto* more = new FocusBox();
                more->setWidthPercentage(60);
                more->setHeight(portraitMode() ? P(84) : S(48));
                more->setCornerRadius(S(12));
                more->setBackgroundColor(palette::card);
                more->setJustifyContent(JustifyContent::CENTER);
                more->setAlignItems(AlignItems::CENTER);
                more->setFocusable(true);
                focusBorder(more);
                more->addView(mkLabel("加载更多", portraitMode() ? P(18) : S(14), palette::textWeak));
                click(more, [this]() {
                    page++;
                    load(page);
                });
                auto* wrap = makeRow();
                wrap->setJustifyContent(JustifyContent::CENTER);
                wrap->addView(more);
                listBox->addView(wrap);
            }
        });
    }, [this, pn](const std::string& e, int) {
        brls::sync([this, e, pn]() {
            if (!listBox) return;
            loading = false;
            if (pn == 1) {
                listBox->clearViews();
                status = mkLabel("分区加载失败：" + e, portraitMode() ? P(19) : S(15), palette::brand);
                listBox->addView(status);
            }
        });
    });
}

// ================= 动态 =================
View* DynamicActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingList(&listBox);
    status = mkLabel("正在加载动态…", portraitMode() ? P(19) : S(15), palette::textWeak);
    listBox->addView(status);
    page = 1;
    load();
    return makeShell(2, scroller, "动态");
}

void DynamicActivity::load() {
    api::dynamicVideos(page, [this](const bilibili::DynamicVideoListResult& items) {
        brls::sync([this, items]() {
            if (!listBox) return;
            if (status) {
                listBox->clearViews();
                status = nullptr;
            }
            for (auto& v : items)
                listBox->addView(makeVideoRow(v.pic, v.title, v.owner.name, v.bvid));
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (status) status->setText("动态加载失败：" + e);
        });
    });
}

// ================= 收藏 =================
View* FavoritesActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingGrid(&listBox);
    status = mkLabel("正在加载收藏…", portraitMode() ? P(19) : S(15), palette::textWeak);
    listBox->addView(status);
    load();
    return makeShell(3, scroller, "收藏");
}

void FavoritesActivity::load() {
    api::watchLater([this](const bilibili::WatchLaterListWrapper& w) {
        brls::sync([this, w]() {
            if (!listBox) return;
            listBox->clearViews();
            status = nullptr;
            GridFiller filler(listBox);
            for (auto& v : w.list)
                filler.add(v.pic, v.title, "稍后再看", v.bvid);
            if (w.list.empty())
                listBox->addView(mkLabel("还没有收藏内容", portraitMode() ? P(19) : S(15), palette::textWeak));
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (!listBox) return;
            listBox->clearViews();
            listBox->addView(mkLabel("收藏加载失败（未登录时为空）", portraitMode() ? P(19) : S(15),
                                     palette::textWeak));
        });
    });
}

// ================= 历史 =================
View* HistoryActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingGrid(&listBox);
    status = mkLabel("正在加载历史…", portraitMode() ? P(19) : S(15), palette::textWeak);
    listBox->addView(status);
    load();
    return makeShell(4, scroller, "历史记录");
}

void HistoryActivity::load() {
    api::history([this](const bilibili::HistoryVideoResultWrapper& w) {
        brls::sync([this, w]() {
            if (!listBox) return;
            listBox->clearViews();
            status = nullptr;
            GridFiller filler(listBox);
            for (auto& v : w.list) {
                std::string sub = v.author_name;
                if (v.progress > 0) sub += " · 已看 " + std::to_string(v.progress) + "%";
                filler.add(v.cover, v.title, sub, v.history.bvid);
            }
            if (w.list.empty())
                listBox->addView(mkLabel("还没有观看记录", portraitMode() ? P(19) : S(15), palette::textWeak));
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (!listBox) return;
            listBox->clearViews();
            listBox->addView(mkLabel("历史加载失败（未登录时为空）", portraitMode() ? P(19) : S(15),
                                     palette::textWeak));
        });
    });
}

// ================= 我的 / 扫码登录 =================
static View* meEntry(const char* iconRes, const std::string& text, std::function<void()> onClick) {
    bool p = portraitMode();
    auto* row = new FocusBox();
    row->setAxis(Axis::ROW);
    row->setWidthPercentage(100);
    row->setHeight(p ? P(96) : S(56));
    row->setCornerRadius(S(12));
    row->setBackgroundColor(palette::card);
    row->setMarginBottom(S(8));
    row->setAlignItems(AlignItems::CENTER);
    row->setPaddingLeft(p ? P(26) : S(18));
    row->setPaddingRight(S(18));
    row->setFocusable(true);
    focusBorder(row);

    row->addView(icon(iconRes, p ? P(26) : S(20)));
    auto* l = mkLabel(text, p ? P(22) : S(15), palette::text);
    l->setMarginLeft(p ? P(18) : S(14));
    row->addView(l);
    auto* sp = new Box();
    sp->setGrow(1);
    row->addView(sp);
    auto* arrow = mkLabel("›", p ? P(22) : S(16), palette::textDim);
    row->addView(arrow);

    row->onFocusChange = [row, l, arrow](bool on) {
        row->setBackgroundColor(on ? palette::nearBg : palette::card);
        l->setTextColor(on ? palette::brand : palette::text);
        arrow->setTextColor(on ? palette::brand : palette::textDim);
    };
    click(row, onClick);
    return row;
}

View* MeActivity::createContentView() {
    bool p = portraitMode();
    infoBox = nullptr;
    status  = nullptr;
    polling = false;

    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* col = new Box(Axis::COLUMN);
    col->setWidthPercentage(100);
    col->setPaddingTop(S(14));
    col->setPaddingLeft(p ? P(34) : S(16));
    col->setPaddingRight(p ? P(34) : S(16));
    col->setPaddingBottom(S(20));
    scroll->setContentView(col);

    infoBox = new Box(Axis::ROW);
    infoBox->setWidthPercentage(100);
    infoBox->setHeight(p ? P(240) : S(108));
    infoBox->setCornerRadius(S(16));
    infoBox->setBackgroundColor(palette::card);
    infoBox->setPaddingLeft(p ? P(30) : S(22));
    infoBox->setPaddingRight(p ? P(26) : S(22));
    infoBox->setAlignItems(AlignItems::CENTER);
    col->addView(infoBox);

    auto* section = mkLabel("我的功能", p ? P(24) : S(17), palette::text);
    section->setMarginTop(S(18));
    section->setMarginBottom(S(10));
    col->addView(section);

    col->addView(meEntry("svg/widget-history.svg", "历史记录", []() {
        Application::pushActivity(new HistoryActivity());
    }));
    col->addView(meEntry("svg/widget-favorite.svg", "我的收藏", []() {
        Application::pushActivity(new FavoritesActivity());
    }));
    col->addView(meEntry("svg/widget-time.svg", "稍后再看", []() {
        Application::pushActivity(new FavoritesActivity());
    }));
    col->addView(meEntry("svg/header-search.svg", "搜索视频 / UP主", []() {
        Application::pushActivity(new SearchActivity());
    }));

    load();
    return makeShell(4, scroll, "我的");
}

void MeActivity::load() {
    if (!infoBox) return;
    api::myInfo([this](const bilibili::UserResult& u) {
        brls::sync([this, u]() {
            if (!infoBox) return;
            bool p = portraitMode();
            setCachedUserName(u.name);
            refreshLoginButton();
            infoBox->clearViews();

            auto* face = new Image();
            face->setWidth(p ? P(132) : S(72));
            face->setHeight(p ? P(132) : S(72));
            face->setCornerRadius(p ? P(66) : S(36));
            face->setBackgroundColor(palette::card2);
            if (!u.face.empty()) ImageHelper::with(face)->load(u.face + ImageHelper::face_ext);
            infoBox->addView(face);

            auto* info = new Box(Axis::COLUMN);
            info->setGrow(1);
            info->setMarginLeft(p ? P(26) : S(18));
            info->addView(mkLabel(u.name, p ? P(34) : S(21), palette::text));
            auto* s = mkLabel("关注 " + std::to_string(u.following) + " · 粉丝 " +
                                  std::to_string(u.follower) + " · 硬币 " + std::to_string((int)u.coins),
                              p ? P(19) : S(13), palette::textDim);
            s->setMarginTop(S(8));
            info->addView(s);
            infoBox->addView(info);
        });
    }, [this](const std::string&, int) {
        brls::sync([this]() {
            if (!infoBox) return;
            bool p = portraitMode();
            infoBox->clearViews();

            auto* info = new Box(Axis::COLUMN);
            info->setGrow(1);
            info->addView(mkLabel("未登录", p ? P(34) : S(21), palette::text));
            auto* s = mkLabel("登录后同步收藏、历史与关注", p ? P(19) : S(13), palette::textDim);
            s->setMarginTop(S(8));
            info->addView(s);
            infoBox->addView(info);

            auto* btn = new FocusBox();
            btn->setWidth(p ? P(200) : S(120));
            btn->setHeight(p ? P(66) : S(40));
            btn->setCornerRadius(S(20));
            btn->setBackgroundColor(palette::brand);
            btn->setJustifyContent(JustifyContent::CENTER);
            btn->setAlignItems(AlignItems::CENTER);
            btn->setFocusable(true);
            focusBorder(btn);
            auto* bl = mkLabel("扫码登录", p ? P(21) : S(14), nvgRGB(0xFF, 0xFF, 0xFF));
            btn->addView(bl);
            btn->onFocusChange = [btn, bl](bool on) {
                btn->setBackgroundColor(on ? palette::nearBg : palette::brand);
                bl->setTextColor(on ? palette::brand : nvgRGB(0xFF, 0xFF, 0xFF));
            };
            click(btn, [this]() { openLoginDialog(); });
            infoBox->addView(btn);
        });
    });
}

void MeActivity::openLoginDialog() {
    if (polling) return;

    bool p = portraitMode();

    auto* box = new Box(Axis::COLUMN);
    box->setWidth(p ? P(520) : 330);
    box->setAlignItems(AlignItems::CENTER);
    auto* t = mkLabel("扫码登录", p ? P(28) : S(19), palette::text);
    box->addView(t);

    qr = qrCreate(p ? P(300) : 200);
    qr->setMarginTop(p ? P(20) : 14);
    box->addView(qr);

    auto* dlg = new Dialog(box);
    dlg->addButton("刷新二维码", [this]() {
        dialog = nullptr;
        refreshQr();
    });
    dlg->addButton("取消", [this]() {
        polling = false;
        loginKey.clear();
        dialog = nullptr;
    });
    dlg->setCancelable(false);
    dialog = dlg;
    dlg->open();

    polling = true;
    refreshQr();
}

void MeActivity::refreshQr() {
    api::loginQr([this](const std::string& url, const std::string& key) {
        brls::sync([this, url, key]() {
            if (!polling || !qr) return;
            loginKey = key;
            qrSet(qr, url);
            startPoll();
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() { Application::notify("二维码获取失败：" + e); });
    });
}

void MeActivity::startPoll() {
    if (!polling || loginKey.empty()) return;
    api::loginPoll(loginKey, [this](int info) {
        brls::sync([this, info]() {
            if (!polling) return;
            if (info == (int)bilibili::LoginInfo::SUCCESS) {
                polling = false;
                if (dialog) {
                    dialog->close();
                    dialog = nullptr;
                }
                qr = nullptr;
                refreshLoginButton();
                load();
                Application::notify("登录成功");
                return;
            }
            if (info != (int)bilibili::LoginInfo::NEED_SCAN && info != (int)bilibili::LoginInfo::NEED_CONFIRM) {
                polling = false;
                Application::notify("二维码已失效，请重新刷新");
                return;
            }
            Threading::delay(2000, [this]() { this->startPoll(); });
        });
    }, [this](const std::string&, int) {
        brls::sync([this]() {
            if (polling) Threading::delay(3000, [this]() { this->startPoll(); });
        });
    });
}

// ================= 搜索 =================
View* SearchActivity::createContentView() {
    bool p = portraitMode();
    auto* col = new Box(Axis::COLUMN);
    col->setWidthPercentage(100);
    col->setHeightPercentage(100);
    col->setPaddingTop(S(12));
    col->setPaddingLeft(p ? P(34) : S(14));
    col->setPaddingRight(p ? P(34) : S(16));

    auto* bar = new Box(Axis::ROW);
    bar->setWidthPercentage(100);
    bar->setAlignItems(AlignItems::CENTER);
    bar->setMarginBottom(S(12));

    keywordView = mkLabel(preset.empty() ? "输入关键词搜索" : preset, p ? P(24) : S(17), palette::text);
    bar->addView(keywordView);

    auto* spacer = new Box();
    spacer->setGrow(1);
    bar->addView(spacer);

    auto* btn = new FocusBox();
    btn->setWidth(p ? P(220) : S(120));
    btn->setHeight(p ? P(64) : S(38));
    btn->setCornerRadius(S(20));
    btn->setBackgroundColor(palette::brand);
    btn->setJustifyContent(JustifyContent::CENTER);
    btn->setAlignItems(AlignItems::CENTER);
    btn->setFocusable(true);
    focusBorder(btn);
    auto* bl = mkLabel("搜索", p ? P(21) : S(14), nvgRGB(0xFF, 0xFF, 0xFF));
    btn->addView(bl);
    btn->onFocusChange = [btn, bl](bool on) {
        btn->setBackgroundColor(on ? palette::nearBg : palette::brand);
        bl->setTextColor(on ? palette::brand : nvgRGB(0xFF, 0xFF, 0xFF));
    };
    click(btn, []() {
        Application::getImeManager()->openForText([](std::string text) {
            if (text.empty()) return;
            Application::notify("搜索：" + text);
        }, "搜索", "视频 / UP 主关键词", 64, "", 0);
    });
    bar->addView(btn);
    col->addView(bar);

    auto* spinnerBox = new Box(Axis::COLUMN);
    spinnerBox->setGrow(1);
    View* gridView = makeScrollingGrid(&listBox);
    spinnerBox->addView(gridView);
    status = mkLabel(preset.empty() ? "输入关键词后开始搜索" : "正在搜索…", p ? P(19) : S(15),
                     palette::textWeak);
    listBox->addView(status);
    col->addView(spinnerBox);

    if (!preset.empty()) {
        keyword = preset;
        doSearch(preset);
    }
    return makeShell(-1, col, "搜索");
}

void SearchActivity::doSearch(const std::string& key) {
    keyword = key;
    api::searchVideo(key, [this](const bilibili::VideoItemSearchListResult& items) {
        brls::sync([this, items]() {
            if (!listBox) return;
            listBox->clearViews();
            status = nullptr;
            GridFiller filler(listBox);
            for (auto& v : items) {
                char buf[32];
                snprintf(buf, sizeof(buf), "%.1f 万播放", v.play / 10000.0);
                filler.add(v.cover, v.title, buf, v.bvid);
            }
            if (items.empty()) {
                listBox->addView(mkLabel("没有找到相关视频", portraitMode() ? P(19) : S(15),
                                         palette::textWeak));
            }
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (!listBox) return;
            listBox->clearViews();
            listBox->addView(mkLabel("搜索失败：" + e, portraitMode() ? P(19) : S(15), palette::brand));
        });
    });
}

}  // namespace bp
