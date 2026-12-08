#pragma once
#include <string>
#include <borealis.hpp>

namespace bp {
// 二维码视图的薄封装：把 lunasvg / qrcodegen 的符号隔离在这个 .cpp 里，
// 避免它们的 namespace 污染其他界面文件（lunasvg 也有 Box，会和 brls::Box 冲突）。
brls::View* qrCreate(float size);
void qrSet(brls::View* view, const std::string& content);
}  // namespace bp
