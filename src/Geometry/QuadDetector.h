// Geometry —— 车位四边形自动检测
//
// 输入一张 BGR 图，输出归一化四边形（取不到则返回 nullopt）。
// 依据四条边的图像特征：
//   左边线 / 右边线：白漆斜线（在图像下半部）
//   近端边线：    白漆横线（画面下缘，横贯）
//   远端边界：    路缘石亮带（不是白漆线）
//
// 用局部对比提取白漆，并按图心与边线覆盖率匹配目标车位的左右线。
// 左右侧分别定位路缘石，拟合远端线。四条边求交得到四个顶点。
#pragma once

#include "Core/Types.h"

#include <opencv2/core.hpp>

#include <optional>

namespace psd {

// 调试信息：检测过程的关键中间量，便于定位是哪条线取错了
struct QuadDebug {
    double threshold = 0;   // 图像中线处的白漆亮度阈值
    double leftA = 0, leftB = 0;
    double rightA = 0, rightB = 0;
    int farY = 0, nearY = 0;    // 远端、近端在图像中线处的行号
    bool farFromCurb = false;   // 远端是否真的从路缘石检出
};

class QuadDetector {
public:
    std::optional<Quad> detect(const cv::Mat& bgr, QuadDebug* debug = nullptr) const;
};

}  // namespace psd
