#include "ui/home.hpp"

#include <borealis.hpp>
#include <cstdio>
#include <string>

#include "core/api_hub.hpp"
#include "ui/shell.hpp"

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
    row->setJustifyContent(JustifyContent::SPACE_BETWEEN);
    return row;
}

View* HomeActivity::createContentView() {
    listBox = nullptr;
    View* scroller = makeScrollingGrid(&listBox);

    statusLabel = new Label();
    statusLabel->setText("正在加载推荐…");
    statusLabel->setFontSize(16);
    statusLabel->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    listBox->addView(statusLabel);

    if (!requested) {
        requested = true;
        loadRecommend();
    }
    return makeShell(0, scroller);
}

void HomeActivity::loadRecommend() {
    api::recommend(1, 24, [this](const bilibili::RecommendVideoListResult& items) {
        brls::sync([this, items]() {
            if (!listBox) return;
            listBox->clearViews();
            statusLabel = nullptr;
            int col = 0;
            Box* row = nullptr;
            for (auto& v : items) {
                if (col == 0) {
                    row = rowBox();
                    listBox->addView(row);
                }
                row->addView(makeVideoCard(v.pic, v.title,
                                           v.owner.name + " · " + fmtCount(v.stat.view) + " 播放",
                                           v.bvid));
                col = (col + 1) % 4;
            }
        });
    }, [this](const std::string& e, int) {
        brls::sync([this, e]() {
            if (!listBox) return;
            if (statusLabel)
                statusLabel->setText("推荐加载失败：" + e);
            else {
                auto* l = new Label();
                l->setText("推荐加载失败：" + e);
                l->setFontSize(16);
                l->setTextColor(nvgRGB(0xFB, 0x72, 0x99));
                listBox->addView(l);
            }
        });
    });
}

}  // namespace bp
