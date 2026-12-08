#include "ui/home.hpp"

#include <borealis.hpp>
#include <cstdio>
#include <string>

#include "core/api_hub.hpp"
#include "ui/shell.hpp"
#include "ui/ui_kit.hpp"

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

static Box* rowBox() {
    auto* row = new Box(Axis::ROW);
    row->setWidthPercentage(100);
    row->setJustifyContent(JustifyContent::FLEX_START);
    return row;
}

// 推荐流里夹着的广告 / 空条目：没有 bvid、没有标题、没有封面的一律不收
static bool isPlayable(const bilibili::RecommendVideoResult& v) {
    return !v.bvid.empty() && !v.title.empty() && !v.pic.empty();
}

View* HomeActivity::createContentView() {
    listBox     = nullptr;
    lastRow     = nullptr;
    colIndex    = 0;
    statusLabel = nullptr;
    moreLabel   = nullptr;

    View* scroller = makeScrollingGrid(&listBox);

    statusLabel = new Label();
    statusLabel->setText("正在加载推荐…");
    statusLabel->setFontSize(portraitMode() ? P(19) : S(15));
    statusLabel->setTextColor(palette::textWeak);
    listBox->addView(statusLabel);

    loadMoreRow = new Box(Axis::ROW);
    loadMoreRow->setWidthPercentage(100);
    loadMoreRow->setJustifyContent(JustifyContent::CENTER);
    loadMoreRow->setMarginTop(S(6));
    loadMoreRow->setMarginBottom(S(18));

    auto* moreBtn = new FocusBox();
    moreBtn->setWidth(portraitMode() ? P(260) : S(160));
    moreBtn->setHeight(portraitMode() ? P(72) : S(44));
    moreBtn->setCornerRadius(S(22));
    moreBtn->setBackgroundColor(palette::card);
    moreBtn->setJustifyContent(JustifyContent::CENTER);
    moreBtn->setAlignItems(AlignItems::CENTER);
    moreBtn->setFocusable(true);
    focusBorder(moreBtn);
    moreLabel = new Label();
    moreLabel->setText("加载更多");
    moreLabel->setFontSize(portraitMode() ? P(19) : S(14));
    moreLabel->setTextColor(palette::textWeak);
    moreBtn->addView(moreLabel);
    moreBtn->onFocusChange = [this](bool on) {
        if (moreLabel) moreLabel->setTextColor(on ? palette::brand : palette::textWeak);
    };
    click(moreBtn, [this]() { loadRecommend(); });
    loadMoreRow->addView(moreBtn);

    if (!requested) {
        requested = true;
        page      = 1;
        loadRecommend();
    } else if (!cache.empty()) {
        listBox->clearViews();
        statusLabel = nullptr;
        colIndex    = 0;
        renderItems();
    }
    return makeShell(0, scroller, "推荐");
}

void HomeActivity::renderItems() {
    if (!listBox) return;
    for (auto& v : cache) {
        if (!isPlayable(v)) continue;
        if (colIndex == 0) {
            lastRow = rowBox();
            listBox->addView(lastRow);
        }
        lastRow->addView(
            makeVideoCard(v.pic, v.title, v.owner.name + " · " + fmtCount(v.stat.view) + " 播放", v.bvid));
        colIndex = (colIndex + 1) % gridCols();
    }
}

void HomeActivity::loadRecommend() {
    if (loading) return;
    if (page > 1 && moreLabel) moreLabel->setText("加载中…");
    loading = true;

    api::recommend(page, 24, [this](const bilibili::RecommendVideoListResult& items) {
        brls::sync([this, items]() {
            if (!listBox) return;
            loading = false;
            if (page == 1) {
                listBox->clearViews();
                statusLabel = nullptr;
                lastRow     = nullptr;
                colIndex    = 0;
                cache.clear();
            }
            if (loadMoreRow) listBox->removeView(loadMoreRow, false);

            for (auto& v : items)
                if (isPlayable(v)) cache.push_back(v);

            renderItems();
            page++;
            if (loadMoreRow) {
                if (moreLabel) moreLabel->setText("加载更多");
                listBox->addView(loadMoreRow);
            }
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (!listBox) return;
            loading = false;
            if (page == 1 && statusLabel) {
                statusLabel->setText("推荐加载失败：" + e);
            } else if (moreLabel) {
                moreLabel->setText("加载失败，重试");
            }
        });
    });
}

}  // namespace bp
