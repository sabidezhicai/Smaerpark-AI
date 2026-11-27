#include "Occupancy/OccupancyJudge.h"

#include <vector>

namespace psd {
namespace {

// 射线法：点是否在多边形内部。
// 做法：从该点向右引水平射线，与多边形边界的交点数为奇数 → 在内部。
bool pointInPolygon(const cv::Point2f& pt, const std::vector<cv::Point2f>& poly) {
    bool inside = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const cv::Point2f& a = poly[i];
        const cv::Point2f& b = poly[j];

        // 该边是否跨越 pt 所在的水平线
        const bool crosses = ((a.y > pt.y) != (b.y > pt.y));
        if (!crosses) continue;

        // 交点是否在 pt 右侧
        const float x = (b.x - a.x) * (pt.y - a.y) / (b.y - a.y) + a.x;
        if (pt.x < x) inside = !inside;
    }
    return inside;
}

}  // namespace

OccupancyJudge::Result OccupancyJudge::decide(const Slot& slot, cv::Size imageSize) const {
    Result result;

    if (!slot.quadDetected || imageSize.width <= 0 || imageSize.height <= 0) {
        return result;   // Unknown：该图没有可用的车位边界
    }

    // 归一化四边形 → 像素坐标
    const float w = static_cast<float>(imageSize.width);
    const float h = static_cast<float>(imageSize.height);
    const std::vector<cv::Point2f> polygon{
        {slot.quad.tl.x * w, slot.quad.tl.y * h},
        {slot.quad.tr.x * w, slot.quad.tr.y * h},
        {slot.quad.br.x * w, slot.quad.br.y * h},
        {slot.quad.bl.x * w, slot.quad.bl.y * h},
    };

    for (const auto& car : slot.rawDetections) {
        // 用"车与地面的接触点"（框底边中点）而不是框中心：
        // 车辆框包含车顶/引擎盖，中心往往落在车位远端线以上的空白处；
        // 底边中点对应车轮触地点，才真正代表"车停在哪里"（实测 GA1：
        // 框中心 y=316 在四边形远端 y=358 之上 → 会被误判成空置）。
        const cv::Point2f contact(car.box.x + car.box.width / 2.f,
                                  car.box.y + car.box.height);
        if (!pointInPolygon(contact, polygon)) continue;   // 邻车：丢弃

        if (!result.car || car.score > result.car->score) {
            result.car = car;
        }
    }

    result.state = result.car ? SlotState::Occupied : SlotState::Empty;
    return result;
}

}  // namespace psd
