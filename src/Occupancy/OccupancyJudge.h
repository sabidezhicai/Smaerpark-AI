// Occupancy —— 占用判定
//
// 职责单一：给定一个车位（四边形 + 该图检测到的所有车辆框），判断它是
// 「占用 / 空置」，占用时把真正停在这格里的那辆车挑出来。
//
// 判据（当前版本，先用最简的）：
//   车辆框的**底边中点**（车轮触地点）落在车位四边形内 → 该车停在本车位；
//   多个框都落在内部时，取置信度最高的那个；
//   一个都没有 → 空置；取不到四边形 → Unknown（按已定策略跳过该图）。
//
// 为什么不用框中心：框包含车顶/引擎盖，中心常落在车位远端线以上（实测 GA1
// 会因此把占用误判成空置）；底边中点才对应"车停在哪里"。
//
// 为什么先不加"重叠面积占比阈值"：先用数据看这条最简判据能不能跑出
// 10 / 7 / 3；若空位被邻车误判，再叠加第二道判据并用实测数据定阈值。
//
// 依赖方向：Occupancy → Core（单向），不认识 Gui / Application / Detection。
#pragma once

#include "Core/Types.h"

#include <opencv2/core.hpp>

#include <optional>

namespace psd {

class OccupancyJudge {
public:
    struct Result {
        SlotState state = SlotState::Unknown;
        std::optional<Car> car;   // 占用时：停在本车位的那辆车
    };

    // imageSize：四边形是归一化坐标，判定时需要换算成像素
    Result decide(const Slot& slot, cv::Size imageSize) const;
};

}  // namespace psd
