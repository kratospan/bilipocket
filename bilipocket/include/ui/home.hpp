#pragma once
#include <borealis.hpp>

namespace bp {
class HomeActivity : public brls::Activity {
public:
    BRLS_NO_COPY(HomeActivity)
    HomeActivity() = default;
    ~HomeActivity() override = default;
    brls::View* createContentView() override;
};
}  // namespace bp
