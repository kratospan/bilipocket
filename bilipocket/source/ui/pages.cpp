#include <borealis/core/thread.hpp>
#include "ui/pages.hpp"
#include "ui/qr_helper.hpp"
#include "ui/ui_kit.hpp"
#include "activity/setting_activity.hpp"

#include <borealis.hpp>
#include <string>

#include "core/api_hub.hpp"
#include "ui/shell.hpp"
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

static Box* pagesRowBox() {
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setJustifyContent(JustifyContent::SPACE_BETWEEN);
    return row;
}

// ================= 分区 =================
static const char* kPartIcon[] = {
    "svg/widget-favorite.svg",     "svg/play-circle-video.svg", "svg/widget-up.svg",
    "svg/widget-video-play-count.svg", "svg/ico-home.svg",      "svg/ico-dynamic.svg",
    "svg/setting_about.svg",       "svg/setting_tools.svg",     "svg/ico-space.svg",
    "svg/widget-coin.svg",         "svg/ico-woman.svg",         "svg/setting_ui.svg",
    "svg/ico-mine.svg",            "svg/widget-time.svg",       "svg/ico-man.svg",
    "svg/widget-people.svg"};

View* PartitionActivity::createContentView() {
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* grid = new Box(Axis::COLUMN);
    grid->setWidthPercentage(100);
    grid->setPaddingTop(16);
    grid->setPaddingLeft(8);
    grid->setPaddingRight(16);

    const char* names[] = {"动画", "番剧", "国创", "电影", "电视剧", "综艺", "纪录片", "游戏",
                           "鬼畜", "音乐", "舞蹈", "科技", "生活", "美食", "动物", "健身"};
    for (int r = 0; r < 4; r++) {
        auto* line = pagesRowBox();
        for (int c = 0; c < 4; c++) {
            int i = r * 4 + c;
            auto* cell = new Box(Axis::ROW);
            cell->setWidthPercentage(23.5);
            cell->setHeight(104);
            cell->setCornerRadius(14);
            cell->setBackgroundColor(palette::card);
            cell->setAlignItems(AlignItems::CENTER);
            cell->setPaddingLeft(16);
            cell->setMarginBottom(14);
            cell->setFocusable(true);

            auto* holder = new Box();
            holder->setWidth(46);
            holder->setHeight(46);
            holder->setCornerRadius(23);
            holder->setBackgroundColor(nvgRGB(0x2A, 0x2B, 0x30));
            holder->setJustifyContent(JustifyContent::CENTER);
            holder->setAlignItems(AlignItems::CENTER);
            holder->addView(icon(kPartIcon[i], 26));
            cell->addView(holder);

            auto* name = mkLabel(names[i], 17, palette::text);
            name->setMarginLeft(12);
            cell->addView(name);

            std::string key = names[i];
            cell->registerClickAction([key](View*) {
                Application::pushActivity(new SearchActivity(key));
                return true;
            });
            line->addView(cell);
        }
        grid->addView(line);
    }
    scroll->setContentView(grid);
    return makeShell(1, scroll);
}

// ================= 动态 =================
View* DynamicActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingList(&listBox);
    status = mkLabel("正在加载动态…", 16, nvgRGB(0x94, 0x99, 0xA0));
    status->setMarginTop(6);
    listBox->addView(status);
    load();
    return makeShell(2, scroller);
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

// ================= 收藏（稍后再看）=================
View* FavoritesActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingList(&listBox);
    auto* caption = mkLabel("我的收藏 · 稍后再看", 20, nvgRGB(0xE7, 0xE7, 0xE9));
    caption->setMarginBottom(12);
    listBox->addView(caption);
    status = mkLabel("正在加载收藏…", 16, nvgRGB(0x94, 0x99, 0xA0));
    status->setMarginTop(6);
    listBox->addView(status);
    load();
    return makeShell(3, scroller);
}

void FavoritesActivity::load() {
    api::watchLater([this](const bilibili::WatchLaterListWrapper& w) {
        brls::sync([this, w]() {
            if (!listBox) return;
            if (status) {
                listBox->clearViews();
                status = nullptr;
                auto* caption = mkLabel("我的收藏 · 稍后再看 " + std::to_string(w.count), 20,
                                        nvgRGB(0xE7, 0xE7, 0xE9));
                caption->setMarginBottom(12);
                listBox->addView(caption);
            }
            for (auto& v : w.list)
                listBox->addView(makeVideoRow(v.pic, v.title, "稍后再看", v.bvid));
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (status) status->setText("收藏加载失败（未登录时为空）：" + e);
        });
    });
}

// ================= 历史 =================
View* HistoryActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingList(&listBox);
    auto* caption = mkLabel("历史记录", 20, nvgRGB(0xE7, 0xE7, 0xE9));
    caption->setMarginBottom(12);
    listBox->addView(caption);
    status = mkLabel("正在加载历史…", 16, nvgRGB(0x94, 0x99, 0xA0));
    status->setMarginTop(6);
    listBox->addView(status);
    load();
    return makeShell(4, scroller, "历史记录");
}

void HistoryActivity::load() {
    api::history([this](const bilibili::HistoryVideoResultWrapper& w) {
        brls::sync([this, w]() {
            if (!listBox) return;
            if (status) {
                listBox->clearViews();
                status = nullptr;
                auto* caption = mkLabel("历史记录", 20, nvgRGB(0xE7, 0xE7, 0xE9));
                caption->setMarginBottom(12);
                listBox->addView(caption);
            }
            for (auto& v : w.list) {
                std::string sub = v.author_name;
                if (v.progress > 0) sub += " · 已看 " + std::to_string(v.progress) + "%";
                listBox->addView(makeVideoRow(v.cover, v.title, sub, v.history.bvid));
            }
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (status) status->setText("历史加载失败（未登录时为空）：" + e);
        });
    });
}

// ================= 我的 / 登录 =================
static View* meEntry(const char* iconRes, const std::string& text, std::function<void()> onClick) {
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setHeight(62);
    row->setCornerRadius(12);
    row->setBackgroundColor(palette::card);
    row->setMarginBottom(10);
    row->setAlignItems(AlignItems::CENTER);
    row->setPaddingLeft(18);
    row->setPaddingRight(18);
    row->setFocusable(true);
    row->addView(icon(iconRes, 22));
    auto* l = new Label();
    l->setText(text);
    l->setFontSize(16);
    l->setTextColor(palette::text);
    l->setMarginLeft(14);
    row->addView(l);
    row->registerClickAction([onClick](View*) {
        onClick();
        return true;
    });
    return row;
}

View* MeActivity::createContentView() {
    auto* scroll = new ScrollingFrame();
    scroll->setWidthPercentage(100);
    scroll->setHeightPercentage(100);

    auto* col = new Box(Axis::COLUMN);
    col->setWidthPercentage(100);
    col->setPaddingTop(18);
    col->setPaddingLeft(12);
    col->setPaddingRight(16);
    scroll->setContentView(col);

    infoBox = new Box(Axis::ROW);
    infoBox->setWidthPercentage(100);
    infoBox->setHeight(118);
    infoBox->setCornerRadius(14);
    infoBox->setBackgroundColor(palette::card);
    infoBox->setPaddingLeft(22);
    infoBox->setPaddingRight(22);
    infoBox->setAlignItems(AlignItems::CENTER);
    col->addView(infoBox);

    auto* section = mkLabel("我的功能", 18, palette::text);
    section->setMarginTop(20);
    section->setMarginBottom(10);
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
    col->addView(meEntry("svg/ico-setting.svg", "设置", []() {
        Application::pushActivity(new SettingActivity());
    }));

    status = mkLabel("", 13, palette::textWeak);
    status->setMarginTop(4);
    col->addView(status);

    load();
    return makeShell(4, scroll, "我的");
}

void MeActivity::load() {
    api::myInfo([this](const bilibili::UserResult& u) {
        brls::sync([this, u]() {
            if (!infoBox) return;
            setCachedUserName(u.name);
            refreshLoginButton();
            infoBox->clearViews();

            auto* face = new Image();
            face->setWidth(76);
            face->setHeight(76);
            face->setCornerRadius(38);
            face->setBackgroundColor(nvgRGB(0x2A, 0x2B, 0x30));
            if (!u.face.empty()) ImageHelper::with(face)->load(u.face + ImageHelper::face_ext);
            infoBox->addView(face);

            auto* info = new Box(Axis::COLUMN);
            info->setGrow(1);
            info->setMarginLeft(18);
            info->addView(mkLabel(u.name, 22, palette::text));
            auto* s = mkLabel("关注 " + std::to_string(u.following) + " · 粉丝 " +
                                  std::to_string(u.follower) + " · 硬币 " + std::to_string((int)u.coins),
                              14, palette::textWeak);
            s->setMarginTop(8);
            info->addView(s);
            infoBox->addView(info);

            if (status) status->setText("");
        });
    }, [this](const std::string&, int) {
        brls::sync([this]() {
            if (!infoBox) return;
            infoBox->clearViews();

            auto* info = new Box(Axis::COLUMN);
            info->setGrow(1);
            info->addView(mkLabel("未登录", 22, palette::text));
            auto* s = mkLabel("登录后同步收藏、历史与关注", 14, palette::textWeak);
            s->setMarginTop(8);
            info->addView(s);
            infoBox->addView(info);

            auto* btn = new Box();
            btn->setWidth(140);
            btn->setHeight(44);
            btn->setCornerRadius(22);
            btn->setBackgroundColor(palette::brand);
            btn->setJustifyContent(JustifyContent::CENTER);
            btn->setAlignItems(AlignItems::CENTER);
            btn->setFocusable(true);
            btn->addView(mkLabel("扫码登录", 15, nvgRGB(0xFF, 0xFF, 0xFF)));
            btn->registerClickAction([this](View*) {
                openLoginDialog();
                return true;
            });
            infoBox->addView(btn);
        });
    });
}

void MeActivity::openLoginDialog() {
    if (polling) return;

    auto* box = new Box(Axis::COLUMN);
    box->setWidth(340);
    box->setAlignItems(AlignItems::CENTER);
    box->addView(mkLabel("扫描二维码登录", 20, palette::text));

    auto* tip = mkLabel("请使用「哔哩哔哩」手机客户端扫码", 13, palette::textWeak);
    tip->setMarginTop(8);
    box->addView(tip);

    qr = qrCreate(220);
    qr->setMarginTop(18);
    box->addView(qr);

    loginStatus = mkLabel("正在获取二维码…", 13, palette::textWeak);
    loginStatus->setMarginTop(12);
    box->addView(loginStatus);

    auto* dlg = new brls::Dialog(box);
    dlg->addButton("取消", [this]() {
        this->polling = false;
        this->loginKey.clear();
    });
    dlg->setCancelable(false);
    dialog = dlg;
    dlg->open();

    polling = true;
    api::loginQr([this](const std::string& url, const std::string& key) {
        brls::sync([this, url, key]() {
            if (!polling) return;
            loginKey = key;
            qrSet(qr, url);
            if (loginStatus) loginStatus->setText("等待扫码…");
            startPoll();
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (loginStatus) loginStatus->setText("获取二维码失败：" + e);
        });
    });
}

void MeActivity::startPoll() {
    if (!polling || loginKey.empty()) return;
    api::loginPoll(loginKey, [this](int info) {
        brls::sync([this, info]() {
            if (!polling) return;
            if (info == (int)bilibili::LoginInfo::SUCCESS) {
                polling = false;
                if (loginStatus) loginStatus->setText("登录成功");
                if (dialog) {
                    dialog->close();
                    dialog = nullptr;
                }
                qr = nullptr;
                refreshLoginButton();
                load();
                return;
            }
            if (info == (int)bilibili::LoginInfo::NEED_SCAN) {
                if (loginStatus) loginStatus->setText("等待扫码…");
            } else if (info == (int)bilibili::LoginInfo::NEED_CONFIRM) {
                if (loginStatus) loginStatus->setText("已在手机确认，正在登录…");
            } else {
                polling = false;
                if (loginStatus) loginStatus->setText("二维码已失效，请关闭后重试");
                return;
            }
            brls::Threading::delay(2000, [this]() { this->startPoll(); });
        });
    }, [this](const std::string&, int) {
        brls::sync([this]() {
            if (polling) brls::Threading::delay(3000, [this]() { this->startPoll(); });
        });
    });
}

// ================= 搜索 =================
View* SearchActivity::createContentView() {
    auto* col = new Box(Axis::COLUMN);
    col->setWidthPercentage(100);
    col->setHeightPercentage(100);
    col->setPaddingTop(14);
    col->setPaddingLeft(12);
    col->setPaddingRight(16);

    auto* bar = new Box(Axis::ROW);
    bar->setWidthPercentage(100);
    bar->setAlignItems(AlignItems::CENTER);
    bar->setMarginBottom(12);

    keywordView = mkLabel(preset.empty() ? "未输入关键词" : preset, 20, nvgRGB(0xE7, 0xE7, 0xE9));
    bar->addView(keywordView);

    auto* btn = new Box();
    btn->setWidth(120);
    btn->setHeight(40);
    btn->setCornerRadius(20);
    btn->setBackgroundColor(nvgRGB(0xFB, 0x72, 0x99));
    btn->setJustifyContent(JustifyContent::CENTER);
    btn->setAlignItems(AlignItems::CENTER);
    btn->setMarginLeft(16);
    btn->setFocusable(true);
    btn->addView(mkLabel("输入关键词", 14, nvgRGB(0xFF, 0xFF, 0xFF)));
    btn->registerClickAction([this](View*) {
        Application::getImeManager()->openForText([this](std::string text) {
            if (text.empty()) return;
            if (keywordView) keywordView->setText(text);
            doSearch(text);
        }, "搜索", "视频 / UP 主关键词", 64, this->keyword, 0);
        return true;
    });
    bar->addView(btn);

    auto* hots = mkLabel("热门分类直搜：动画 / 音乐 / 游戏 / 科技 / 生活", 13, nvgRGB(0x94, 0x99, 0xA0));
    hots->setMarginLeft(16);
    bar->addView(hots);
    col->addView(bar);

    listBox = nullptr;
    // 搜索结果用 4 列网格
    auto* spinnerBox = new Box(Axis::COLUMN);
    spinnerBox->setGrow(1);
    auto* gridView = makeScrollingGrid(&listBox);
    spinnerBox->addView(gridView);

    status = mkLabel("输入关键词后开始搜索", 16, nvgRGB(0x94, 0x99, 0xA0));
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
            int col = 0;
            Box* row = nullptr;
            for (auto& v : items) {
                if (col == 0) {
                    row = pagesRowBox();
                    listBox->addView(row);
                }
                row->addView(makeVideoCard(v.cover, v.title, std::to_string(v.play) + " 播放", v.bvid));
                col = (col + 1) % 4;
            }
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (!listBox) return;
            status = mkLabel("搜索失败：" + e, 16, nvgRGB(0xFB, 0x72, 0x99));
            listBox->clearViews();
            listBox->addView(status);
        });
    });
}

}  // namespace bp
