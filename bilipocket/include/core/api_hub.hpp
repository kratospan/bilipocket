#pragma once
// BiliPocket 接口层：把 wiliwili 底座已有的 B 站接口统一收口在这里，
// 页面只调用 bp::api::*，不再各页面各自拼 BilibiliClient。
#include <functional>
#include <string>
#include <vector>

#include "bilibili.h"
#include "bilibili/result/home_result.h"
#include "bilibili/result/home_hots_all_result.h"
#include "bilibili/result/dynamic_video.h"
#include "bilibili/result/search_result.h"
#include "bilibili/result/mine_history_result.h"
#include "bilibili/result/mine_later_result.h"
#include "bilibili/result/mine_collection_result.h"
#include "bilibili/result/video_detail_result.h"
#include "bilibili/result/user_result.h"

namespace bp {
namespace api {

using Err = std::function<void(const std::string&, int)>;

// 登录
void loginQr(std::function<void(const std::string& url, const std::string& key)> ok, Err err);
void loginPoll(const std::string& key, std::function<void(int)> ok, Err err);
void myInfo(std::function<void(const bilibili::UserResult&)> ok, Err err);

// 首页 / 热门
void recommend(int index, int num,
               std::function<void(const bilibili::RecommendVideoListResult&)> ok, Err err);
void hotsAll(int index, int num,
             std::function<void(const bilibili::HotsAllVideoListResult&)> ok, Err err);

// 分区视频流（真分区数据，不是搜索）
class RegionVideo {
public:
    std::string bvid;
    uint64_t cid = 0;
    std::string pic;
    std::string title;
    int duration = 0;
    bilibili::UserSimpleResult owner;
    bilibili::VideoSimpleStateResult stat;
};
typedef std::vector<RegionVideo> RegionVideoList;

void regionFeed(int rid, int pn, std::function<void(const RegionVideoList&)> ok, Err err);

// 动态
void dynamicVideos(int page, std::function<void(const bilibili::DynamicVideoListResult&)> ok, Err err);

// 搜索
void searchVideo(const std::string& key,
                 std::function<void(const bilibili::VideoItemSearchListResult&)> ok, Err err);
void searchHots(std::function<void(const bilibili::SearchHotsResultWrapper&)> ok, Err err);

// 我的
void history(std::function<void(const bilibili::HistoryVideoResultWrapper&)> ok, Err err);
void watchLater(std::function<void(const bilibili::WatchLaterListWrapper&)> ok, Err err);
void collections(std::function<void(const bilibili::CollectionListResultWrapper&)> ok, Err err);
void collectionVideos(uint64_t id,
                      std::function<void(const bilibili::CollectionVideoListResultWrapper&)> ok, Err err);

// 视频详情 / 播放
void videoDetail(const std::string& bvid,
                 std::function<void(const bilibili::VideoDetailResult&)> ok, Err err);
void playUrl(const std::string& bvid, uint64_t cid,
             std::function<void(const bilibili::VideoUrlResult&)> ok, Err err);

// 评论
void comments(const std::string& oid, int next,
              std::function<void(const bilibili::VideoCommentResultWrapper&)> ok, Err err);

}  // namespace api
}  // namespace bp
