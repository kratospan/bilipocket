#include "core/api_hub.hpp"

namespace bp {
namespace api {

using namespace bilibili;

static Err wrap(Err err) {
    return [err](const std::string& e) {
        if (err) err(e);
    };
}

void loginQr(std::function<void(const std::string&, const std::string&)> ok, Err err) {
    BilibiliClient::get_login_url_v2(
        [ok](std::string url, std::string key) {
            if (ok) ok(url, key);
        },
        wrap(err));
}

void loginPoll(const std::string& key, std::function<void(int)> ok, Err err) {
    BilibiliClient::get_login_info_v2(
        key, "BiliPocket", "bilipocket-switch",
        [ok](enum LoginInfo info) {
            if (ok) ok((int)info);
        },
        wrap(err));
}

void myInfo(std::function<void(const UserResult&)> ok, Err err) {
    BilibiliClient::get_my_info(
        [ok](UserResult r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void recommend(int index, int num, std::function<void(const RecommendVideoListResult&)> ok, Err err) {
    BilibiliClient::get_recommend(
        index, num, 0, "V1", 3, 4,
        [ok](const RecommendVideoListResultWrapper& r) {
            if (ok) ok(r.item);
        },
        wrap(err));
}

void hotsAll(int index, int num, std::function<void(const HotsAllVideoListResult&)> ok, Err err) {
    BilibiliClient::get_hots_all(
        index, num,
        [ok](HotsAllVideoListResult list, bool) {
            if (ok) ok(list);
        },
        wrap(err));
}

void dynamicVideos(int page, std::function<void(const DynamicVideoListResult&)> ok, Err err) {
    BilibiliClient::dynamic_video(
        page, "",
        [ok](const DynamicVideoListResultWrapper& r) {
            if (ok) ok(r.items);
        },
        wrap(err));
}

void dynamicDetail(const std::string& id, Err err) {
    BilibiliClient::get_dynamic_detail(id, [](auto&) {}, wrap(err));
}

void searchVideo(const std::string& key, std::function<void(const VideoItemSearchListResult&)> ok, Err err) {
    BilibiliClient::search_video(
        key, "video", 1, "",
        [ok](SearchResult r) {
            if (ok) ok(r.result);
        },
        wrap(err));
}

void searchHots(std::function<void(const SearchHotsResultWrapper&)> ok, Err err) {
    BilibiliClient::get_search_hots(
        20,
        [ok](SearchHotsResultWrapper r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void history(std::function<void(const HistoryVideoResultWrapper&)> ok, Err err) {
    BilibiliClient::get_my_history(
        HistoryVideoListCursor{},
        [ok](HistoryVideoResultWrapper r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void watchLater(std::function<void(const WatchLaterListWrapper&)> ok, Err err) {
    BilibiliClient::getWatchLater(
        [ok](WatchLaterListWrapper r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void collections(std::function<void(const CollectionListResultWrapper&)> ok, Err err) {
    BilibiliClient::get_my_collection_list(
        (uint64_t)0, 1, 20, 1,
        [ok](CollectionListResultWrapper r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void collectionVideos(uint64_t id,
                      std::function<void(const CollectionVideoListResultWrapper&)> ok, Err err) {
    BilibiliClient::get_collection_video_list(
        (int)id, 1, 20, 1,
        [ok](CollectionVideoListResultWrapper r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void videoDetail(const std::string& bvid, std::function<void(const VideoDetailResult&)> ok, Err err) {
    BilibiliClient::get_video_detail(
        bvid,
        [ok](VideoDetailResult r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void playUrl(const std::string& bvid, uint64_t cid, std::function<void(const VideoUrlResult&)> ok, Err err) {
    BilibiliClient::get_video_url(
        bvid, cid, 64,
        [ok](VideoUrlResult r) {
            if (ok) ok(r);
        },
        wrap(err));
}

void comments(const std::string& oid, int next,
              std::function<void(const VideoCommentResultWrapper&)> ok, Err err) {
    BilibiliClient::get_comment(
        oid, next, 3, 1,
        [ok](VideoCommentResultWrapper r) {
            if (ok) ok(r);
        },
        wrap(err));
}

}  // namespace api
}  // namespace bp
