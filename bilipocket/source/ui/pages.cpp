#include <borealis/core/thread.hpp>
#include "ui/pages.hpp"
#include "view/qr_image.hpp"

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
            cell->setHeight(112);
            cell->setCornerRadius(12);
            cell->setBackgroundColor(nvgRGB(0x23, 0x24, 0x27));
            cell->setAlignItems(AlignItems::CENTER);
            cell->setPaddingLeft(18);
            cell->setMarginBottom(16);
            cell->setFocusable(true);

            auto* circle = new Box();
            circle->setWidth(44);
            circle->setHeight(44);
            circle->setCornerRadius(22);
            circle->setBackgroundColor(nvgRGB(0x3A, 0x2F, 0x35));
            cell->addView(circle);

            auto* name = mkLabel(names[i], 18, nvgRGB(0xE7, 0xE7, 0xE9));
            name->setMarginLeft(14);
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
    return makeShell(4, scroller);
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
View* MeActivity::createContentView() {
    auto* col = new Box(Axis::COLUMN);
    col->setWidthPercentage(100);
    col->setHeightPercentage(100);
    col->setPaddingTop(20);
    col->setPaddingLeft(12);
    col->setPaddingRight(16);

    auto* card = new Box(Axis::COLUMN);
    card->setWidthPercentage(100);
    card->setHeight(200);
    card->setCornerRadius(16);
    card->setBackgroundColor(nvgRGB(0x23, 0x24, 0x27));
    card->setPaddingLeft(24);
    card->setPaddingTop(22);

    infoBox = new Box(Axis::COLUMN);
    infoBox->setWidthPercentage(100);
    infoBox->addView(mkLabel("未登录", 22, nvgRGB(0xE7, 0xE7, 0xE9)));
    auto* tip = mkLabel("登录后可同步收藏、历史与关注", 14, nvgRGB(0x94, 0x99, 0xA0));
    tip->setMarginTop(8);
    infoBox->addView(tip);
    card->addView(infoBox);

    auto* actions = new Box(Axis::ROW);
    actions->setMarginTop(20);
    actions->setWidthPercentage(100);

    auto* qrBtn = new Box();
    qrBtn->setWidth(150);
    qrBtn->setHeight(44);
    qrBtn->setCornerRadius(22);
    qrBtn->setBackgroundColor(nvgRGB(0xFB, 0x72, 0x99));
    qrBtn->setJustifyContent(JustifyContent::CENTER);
    qrBtn->setAlignItems(AlignItems::CENTER);
    qrBtn->setFocusable(true);
    qrBtn->addView(mkLabel("获取登录二维码", 15, nvgRGB(0xFF, 0xFF, 0xFF)));
    qrBtn->registerClickAction([this](View*) {
        if (status) status->setText("正在获取二维码…");
        api::loginQr([this](const std::string& url, const std::string& key) {
            brls::sync([this, url, key]() {
                loginKey = key;
                if (!qr) {
                    qr = new QRImage();
                    qr->setWidth(200);
                    qr->setHeight(200);
                    qr->setMarginTop(16);
                    qr->setQRMainColor(nvgRGB(0, 0, 0));
                    qr->setQRBackgroundColor(nvgRGB(0xFF, 0xFF, 0xFF));
                    if (infoBox) infoBox->addView(qr);
                }
                qr->setImageFromQRContent(url);
                if (status) status->setText("请使用「哔哩哔哩」客户端扫码登录");
                if (!polling) {
                    polling = true;
                    startPoll();
                }
            });
        }, [this](const std::string& e, int) {
            brls::sync([this, e]() {
                if (status) status->setText("获取二维码失败：" + e);
            });
        });
        return true;
    });
    actions->addView(qrBtn);

    auto* pollBtn = new Box();
    pollBtn->setWidth(150);
    pollBtn->setHeight(44);
    pollBtn->setCornerRadius(22);
    pollBtn->setBackgroundColor(nvgRGB(0x1F, 0x20, 0x22));
    pollBtn->setJustifyContent(JustifyContent::CENTER);
    pollBtn->setAlignItems(AlignItems::CENTER);
    pollBtn->setMarginLeft(14);
    pollBtn->setFocusable(true);
    pollBtn->addView(mkLabel("刷新登录状态", 15, nvgRGB(0xE7, 0xE7, 0xE9)));
    pollBtn->registerClickAction([this](View*) {
        if (status) status->setText("检查登录状态…");
        api::myInfo([this](const bilibili::UserResult& u) {
            brls::sync([this, u]() {
                if (!infoBox) return;
                infoBox->clearViews();
                infoBox->addView(mkLabel(u.name, 22, nvgRGB(0xE7, 0xE7, 0xE9)));
                auto* s = mkLabel("关注 " + std::to_string(u.following) + " · 粉丝 " +
                                      std::to_string(u.follower) + " · 硬币 " +
                                      std::to_string((int)u.coins),
                                  14, nvgRGB(0x94, 0x99, 0xA0));
                s->setMarginTop(8);
                infoBox->addView(s);
                if (status) status->setText("已登录");
            });
        }, [this](const std::string& e, int) {
            brls::sync([this, e]() {
                if (status) status->setText("未登录：" + e);
            });
        });
        return true;
    });
    actions->addView(pollBtn);
    card->addView(actions);
    col->addView(card);

    status = mkLabel("未登录状态下，收藏 / 历史接口会返回空", 14, nvgRGB(0x94, 0x99, 0xA0));
    status->setMarginTop(16);
    col->addView(status);

    load();
    return makeShell(4, col);
}

void MeActivity::load() {
    api::myInfo([this](const bilibili::UserResult& u) {
        brls::sync([this, u]() {
            if (!infoBox) return;
            infoBox->clearViews();
            infoBox->addView(mkLabel(u.name, 22, nvgRGB(0xE7, 0xE7, 0xE9)));
            auto* s = mkLabel("关注 " + std::to_string(u.following) + " · 粉丝 " +
                                  std::to_string(u.follower), 14, nvgRGB(0x94, 0x99, 0xA0));
            s->setMarginTop(8);
            infoBox->addView(s);
            if (status) status->setText("已登录");
        });
    }, [this](const std::string&, int) {
        brls::sync([this]() {
            if (status) status->setText("未登录状态下，收藏 / 历史接口会返回空");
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
                if (qr) qr->setImageFromQRContent("");
                if (status) status->setText("登录成功，正在读取账号信息…");
                load();
                return;
            }
            if (info == (int)bilibili::LoginInfo::NEED_SCAN) {
                if (status) status->setText("请使用「哔哩哔哩」客户端扫码登录");
            } else if (info == (int)bilibili::LoginInfo::NEED_CONFIRM) {
                if (status) status->setText("已在手机确认，正在登录…");
            } else {
                polling = false;
                if (qr) qr->setImageFromQRContent("");
                if (status) status->setText("二维码已失效，请点「获取登录二维码」重试");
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
    return makeShell(-1, col);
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
