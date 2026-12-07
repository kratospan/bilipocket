#pragma once
// 统一外壳：顶栏（播放字标 + 搜索条 + 登录 + 三个圆钮）+ 左侧五项导航 + 内容区
#include <borealis.hpp>

namespace bp {

// active: 0 推荐 / 1 分区 / 2 动态 / 3 收藏 / 4 我的
brls::View* makeShell(int active, brls::View* content);

// 卡片（封面 + 标题 + 副标题），bvid 非空时可点击进播放页
brls::View* makeVideoCard(const std::string& cover, const std::string& title,
                          const std::string& sub, const std::string& bvid);

// 列表行（小封面 + 标题 + 副标题）
brls::View* makeVideoRow(const std::string& cover, const std::string& title,
                         const std::string& sub, const std::string& bvid);

// 可滚动网格/列表，返回外层滚动容器，内容容器通过出参拿到
brls::View* makeScrollingGrid(brls::Box** gridOut);
brls::View* makeScrollingList(brls::Box** listOut);

void openPlayer(const std::string& bvid);

}  // namespace bp
