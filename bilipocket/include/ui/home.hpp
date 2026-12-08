#pragma once
#include <borealis.hpp>

namespace bp {
class HomeActivity : public brls::Activity {
public:
    HomeActivity() = default;
    ~HomeActivity() override = default;
    brls::View* createContentView() override;

private:
    void loadRecommend();

    brls::Box* listBox       = nullptr;
    brls::Label* statusLabel = nullptr;
    brls::Box* loadMoreRow   = nullptr;
    brls::Label* moreLabel   = nullptr;
    brls::Box* lastRow       = nullptr;
    bool requested           = false;
    bool loading             = false;
    int page                 = 1;
    int colIndex             = 0;
};
}  // namespace bp
