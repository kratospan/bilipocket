// BiliPocket 新界面层入口：只保留应用启动所需的最少环节
#include <borealis.hpp>

#ifdef __SWITCH__
#include <switch.h>
#endif

#include "utils/config_helper.hpp"
#include "ui/home.hpp"
#include "ui/ui_kit.hpp"

int main(int argc, char* argv[]) {
    ProgramConfig::instance().init();

    if (!brls::Application::init()) {
        brls::Logger::error("BiliPocket: 初始化失败");
        return EXIT_FAILURE;
    }

    brls::Application::getPlatform()->exitToHomeMode(true);
    brls::Application::createWindow("BiliPocket");

    Register::initCustomView();
    Register::initCustomTheme();
    Register::initCustomStyle();
    bp::applyTheme();  // 聚焦框改回主题粉

#ifdef __SWITCH__
    // 电视模式（底座）强制横屏，只有掌机模式才认竖屏
    if (appletGetOperationMode() == AppletOperationMode_Console) bp::setPortraitMode(false);
#endif
    bp::applyPortraitToApp();

    brls::Application::getPlatform()->disableScreenDimming(false);
    brls::Application::pushActivity(new bp::HomeActivity());

    while (brls::Application::mainLoop()) {}

    ProgramConfig::instance().exit(argv);
    return EXIT_SUCCESS;
}
