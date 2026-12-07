// BiliPocket 新界面层入口（基于 borealis 框架，版式按网页版方案重写）
#include <borealis.hpp>
#include <borealis/core/application.hpp>
#include <borealis/views/label.hpp>
#include <borealis/views/box.hpp>

static brls::View* buildPlaceholder() {
    auto* root = new brls::Box(brls::Axis::COLUMN);
    root->setBackgroundColor(nvgRGB(0x17, 0x18, 0x1A));
    root->setJustifyContent(brls::JustifyContent::CENTER);
    root->setAlignItems(brls::AlignItems::CENTER);

    auto* title = new brls::Label();
    title->setText("BiliPocket");
    title->setFontSize(48);
    title->setTextColor(nvgRGB(0xFB, 0x72, 0x99));
    root->addView(title);

    auto* sub = new brls::Label();
    sub->setText("new UI · 竖屏 720x1280 · 界面层重写中");
    sub->setFontSize(22);
    sub->setTextColor(nvgRGB(0x94, 0x99, 0xA0));
    sub->setMarginTop(16);
    root->addView(sub);
    return root;
}

int main(int argc, char** argv) {
    brls::Logger::setLogLevel(brls::LogLevel::LOG_INFO);
    if (!brls::Application::init()) {
        brls::Logger::error("BiliPocket: 初始化失败");
        return -1;
    }
    brls::Application::createWindow("BiliPocket");
    brls::Application::getPlatform()->getVideoContext()->waitSetup();
    brls::Application::pushView(buildPlaceholder(), brls::ViewAnimation::NONE);
    while (brls::Application::mainLoop()) {}
    return 0;
}
