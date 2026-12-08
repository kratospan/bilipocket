#pragma once
#include <borealis.hpp>
#include <string>
#include <utility>

#include "ui/home.hpp"

namespace bp {

class SettingsActivity;

// 所有页面基类：横竖屏切换 / 缩放切换时就地重建内容
class Page : public brls::Activity {
public:
    void reloadContent() { setContentView(createContentView()); }
    brls::View* createContentView() override { return nullptr; }
};

// 分区宫格
class PartitionActivity : public Page {
public:
    brls::View* createContentView() override;
};

// 单个分区的视频流：真正调 /x/web-interface/dynamic/region
class RegionActivity : public Page {
public:
    RegionActivity(std::string name, int rid) : name(std::move(name)), rid(rid) {}
    brls::View* createContentView() override;

private:
    void load(int pn);
    std::string name;
    int rid;
    int page    = 1;
    bool loading = false;
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
};

class DynamicActivity : public Page {
public:
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
    int page            = 1;
};

class FavoritesActivity : public Page {
public:
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
};

class HistoryActivity : public Page {
public:
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
};

class MeActivity : public Page {
public:
    brls::View* createContentView() override;

private:
    void load();
    void startPoll();
    void openLoginDialog();
    void refreshQr();
    brls::Box* infoBox       = nullptr;
    brls::Label* status      = nullptr;
    brls::View* qr           = nullptr;
    brls::Dialog* dialog     = nullptr;
    std::string loginKey;
    bool polling = false;
};

class SearchActivity : public Page {
public:
    SearchActivity() = default;
    explicit SearchActivity(std::string key) : preset(std::move(key)) {}
    brls::View* createContentView() override;

private:
    void doSearch(const std::string& key);
    brls::Box* listBox       = nullptr;
    brls::Label* status      = nullptr;
    brls::Label* keywordView = nullptr;
    std::string preset;
    std::string keyword;
};

}  // namespace bp
