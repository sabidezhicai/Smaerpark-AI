#include "Detection/Detector.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

namespace psd {
namespace {

constexpr int   kInputSize = 640;    // YOLOv8 输入边长
constexpr float kScoreThr  = 0.25f;  // 置信度阈值
constexpr float kNmsThr    = 0.45f;  // NMS IoU 阈值

// COCO 类别：只保留车辆
constexpr int kCar = 2;
constexpr int kBus = 5;
constexpr int kTruck = 7;

bool isVehicle(int id) { return id == kCar || id == kBus || id == kTruck; }

}  // namespace

bool Detector::load(const std::string& modelPath) {
    net_ = cv::dnn::readNetFromONNX(modelPath);   // 失败时抛 cv::Exception，由调用方处理
    return ready();
}

std::vector<Car> Detector::detect(const cv::Mat& bgr) {
    std::vector<Car> cars;
    if (!ready() || bgr.empty()) return cars;

    const int W = bgr.cols;
    const int H = bgr.rows;

    // ---- letterbox：保持长宽比缩放到 640×640，空白填灰 ----
    const float ratio = std::min(kInputSize / static_cast<float>(W),
                                 kInputSize / static_cast<float>(H));
    const int newW = static_cast<int>(std::round(W * ratio));
    const int newH = static_cast<int>(std::round(H * ratio));
    const int padX = (kInputSize - newW) / 2;
    const int padY = (kInputSize - newH) / 2;

    cv::Mat padded(kInputSize, kInputSize, bgr.type(), cv::Scalar(114, 114, 114));
    cv::resize(bgr, padded(cv::Rect(padX, padY, newW, newH)), cv::Size(newW, newH));

    // ---- 前向 ----
    net_.setInput(cv::dnn::blobFromImage(padded, 1.0 / 255.0, cv::Size(kInputSize, kInputSize),
                                         cv::Scalar(), true, false));
    cv::Mat out = net_.forward();          // [1, 84, 8400]
    if (out.dims == 3) {
        out = out.reshape(1, out.size[1]); // 84 行（4 个框参数 + 80 类）× 8400 列
    }
    if (out.rows > out.cols) {
        cv::transpose(out, out);           // 兼容通道在后的导出
    }

    // ---- 解码 + 类别过滤 ----
    std::vector<cv::Rect> boxes;
    std::vector<float> scores;
    std::vector<Car> candidates;

    for (int c = 0; c < out.cols; ++c) {
        int bestId = 0;
        float best = 0.f;
        for (int r = 4; r < out.rows; ++r) {
            const float score = out.at<float>(r, c);
            if (score > best) { best = score; bestId = r - 4; }
        }
        if (best < kScoreThr || !isVehicle(bestId)) continue;

        float cx = out.at<float>(0, c);
        float cy = out.at<float>(1, c);
        float w = out.at<float>(2, c);
        float h = out.at<float>(3, c);

        // 本模型的框参数归一化在 0-1（不是 640 像素），这里统一换算到 letterbox 坐标
        if (w > 0.f && w <= 1.5f && h > 0.f && h <= 1.5f) {
            cx *= kInputSize;
            cy *= kInputSize;
            w *= kInputSize;
            h *= kInputSize;
        }

        // letterbox 坐标 → 原图坐标
        const float x1 = (cx - w / 2 - padX) / ratio;
        const float y1 = (cy - h / 2 - padY) / ratio;

        boxes.emplace_back(cv::Rect(cv::Point(static_cast<int>(x1), static_cast<int>(y1)),
                                    cv::Point(static_cast<int>(x1 + w / ratio),
                                              static_cast<int>(y1 + h / ratio))));
        scores.push_back(best);

        Car car;
        car.score = best;
        candidates.push_back(car);
    }

    // ---- NMS ----
    std::vector<int> keep;
    cv::dnn::NMSBoxes(boxes, scores, kScoreThr, kNmsThr, keep);

    for (int i : keep) {
        Car car = candidates[i];
        car.box = cv::Rect2f(boxes[i]);
        cars.push_back(car);
    }
    return cars;
}

}  // namespace psd
