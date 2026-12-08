#pragma once
// 统一外壳：顶栏（播放图标 + 当前页标题 + 搜索条 + 账号 + 三个圆钮）+ 左侧六项导航 + 内容区
#include <borealis.hpp>
#include <string>

namespace bp {

// active: 0 推荐 / 1 分区 / 2 动态 / 3 收藏 / 4 我的 / 5 设置 / -1 其它页面
// pageTitle 为空时按 active 取默认标题
brls::View* makeShell(int active, brls::View* content, const std::string& pageTitle = "");

// 卡片（封面 + 标题 + 副标题），bvid 非空时可点击进播放页
brls::View* makeVideoCard(const std::string& cover, const std::string& title,
                          const std::string& sub, const std::string& bvid);

// 列表行（小封面 + 标题 + 副标题）
brls::View* makeVideoRow(const std::string& cover, const std::string& title,
                         const std::string& sub, const std::string& bvid);

// 可滚动网格/列表，返回外层滚动容器，内容容器通过出参拿到
brls::View* makeScrollingGrid(brls::Box** gridOut);
brls::View* makeScrollingList(brls::Box** listOut);

// 顶栏账号按钮随之刷新（登录成功后调用）
void refreshLoginButton();

void openPlayer(const std::string& bvid);

}  // namespace bp
