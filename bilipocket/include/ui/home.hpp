#pragma once
#include <borealis.hpp>

namespace bp {
class HomeActivity : public brls::Activity {
public:
    BRLS_NO_COPY(HomeActivity)
    HomeActivity() = default;
    ~HomeActivity() override = default;
    brls::View* createContentView() override;

private:
    void loadRecommend();

    brls::Box* listBox       = nullptr;
    brls::Label* statusLabel = nullptr;
    bool requested           = false;
};
}  // namespace bp
