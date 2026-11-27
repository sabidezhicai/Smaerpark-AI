// Detection —— 车辆检测模块
//
// 职责单一：给定一张 BGR 图，返回图中的车辆（car / bus / truck）。
// 内部完成：letterbox → 归一化 → YOLOv8 前向 → 解码 → 类别过滤 → NMS。
//
// 说明：
//   * 输出复用 Core 的 Car，只填 box / score；车牌、颜色、品牌由后续模块填。
//   * 阈值（score 0.25 / NMS 0.45）就定在这里，不额外做配置文件——够用即可。
//   * 依赖方向：Detection → Core（单向），不认识 Gui / Application。
#pragma once

#include "Core/Types.h"

#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>

#include <string>
#include <vector>

namespace psd {

class Detector {
public:
    // 加载 ONNX 模型；返回 false 表示模型不可用（调用方可选择跳过检测）
    bool load(const std::string& modelPath);

    bool ready() const { return !net_.empty(); }

    // 检测一张图；未加载模型时返回空。
    // 注意：不是 const —— cv::dnn::Net::setInput()/forward() 会修改网络内部状态。
    std::vector<Car> detect(const cv::Mat& bgr);

private:
    cv::dnn::Net net_;
};

}  // namespace psd
