#pragma once
#include <borealis.hpp>

#include "ui/pages.hpp"

namespace bp {

// 自绘设置页：不再复用 wiliwili 的设置与文案
class SettingsActivity : public Page {
public:
    brls::View* createContentView() override;
};

}  // namespace bp
