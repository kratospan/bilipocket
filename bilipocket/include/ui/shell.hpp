#pragma once
// 统一外壳：横屏（顶栏 + 左侧导航 + 底栏）/ 竖屏（顶栏 + 底部四页签）
#include <borealis.hpp>
#include <string>

namespace bp {

// active: 0 推荐 / 1 分区 / 2 动态 / 3 收藏 / 4 我的 / 5 设置 / -1 其它页面
brls::View* makeShell(int active, brls::View* content, const std::string& pageTitle = "");

brls::View* makeVideoCard(const std::string& cover, const std::string& title,
                          const std::string& sub, const std::string& bvid);

brls::View* makeVideoRow(const std::string& cover, const std::string& title,
                         const std::string& sub, const std::string& bvid);

brls::View* makeScrollingGrid(brls::Box** gridOut);
brls::View* makeScrollingList(brls::Box** listOut);

// 网格行的公共容器
brls::Box* makeRow();

void refreshLoginButton();

void openPlayer(const std::string& bvid);

// 横屏 / 竖屏切换：改写配置并就地重建所有 bp 页面
void togglePortrait();
void reloadPages();

}  // namespace bp
