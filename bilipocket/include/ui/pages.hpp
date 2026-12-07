#pragma once
#include <borealis.hpp>
#include <string>
#include <utility>

#include "ui/home.hpp"

namespace bp {

class PartitionActivity : public brls::Activity {
public:
    BRLS_NO_COPY(PartitionActivity)
    PartitionActivity() = default;
    brls::View* createContentView() override;
};

class DynamicActivity : public brls::Activity {
public:
    BRLS_NO_COPY(DynamicActivity)
    DynamicActivity() = default;
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
    int page            = 1;
};

class FavoritesActivity : public brls::Activity {
public:
    BRLS_NO_COPY(FavoritesActivity)
    FavoritesActivity() = default;
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
};

class HistoryActivity : public brls::Activity {
public:
    BRLS_NO_COPY(HistoryActivity)
    HistoryActivity() = default;
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* listBox  = nullptr;
    brls::Label* status = nullptr;
};

class MeActivity : public brls::Activity {
public:
    BRLS_NO_COPY(MeActivity)
    MeActivity() = default;
    brls::View* createContentView() override;

private:
    void load();
    brls::Box* infoBox  = nullptr;
    brls::Label* status = nullptr;
};

class SearchActivity : public brls::Activity {
public:
    BRLS_NO_COPY(SearchActivity)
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
