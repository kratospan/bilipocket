#pragma once
#include <borealis.hpp>
#include <vector>

#include "bilibili/result/home_result.h"

namespace bp {
class HomeActivity : public brls::Activity {
public:
    HomeActivity() = default;
    ~HomeActivity() override = default;
    brls::View* createContentView() override;

private:
    void loadRecommend();
    void renderItems();

    brls::Box* listBox       = nullptr;
    brls::Label* statusLabel = nullptr;
    brls::Box* loadMoreRow   = nullptr;
    brls::Label* moreLabel   = nullptr;
    brls::Box* lastRow       = nullptr;
    std::vector<bilibili::RecommendVideoResult> cache;
    bool requested = false;
    bool loading   = false;
    int page       = 1;
    int colIndex   = 0;
};
}  // namespace bp
