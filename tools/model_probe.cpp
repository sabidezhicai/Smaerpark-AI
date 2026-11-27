// model_probe —— 模型验证工具（不是产品功能）
//
// 只做"验证 + 可视化"：复用 Detection 模块的 Detector，不再自己实现推理/解码。
// 用法：
//   model_probe <model.onnx>                      只验证加载
//   model_probe <model.onnx> <image> [out.jpg]    加载 + 推理 + 画框
#include "Detection/Detector.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cstdio>

#ifdef _WIN32
#include <windows.h>   // NOMINMAX 由 CMake 的 project_options 统一提供
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc < 2) {
        std::printf("用法: model_probe <model.onnx> [image] [out.jpg]\n");
        return 2;
    }

    psd::Detector detector;
    try {
        detector.load(argv[1]);
    } catch (const cv::Exception& e) {
        std::printf("加载失败: %s\n", e.err.c_str());
        return 1;
    }
    std::printf("加载成功（OpenCV %s）\n", CV_VERSION);

    if (argc < 3) {
        return 0;
    }

    const cv::Mat image = cv::imread(argv[2]);
    if (image.empty()) {
        std::printf("读图失败: %s\n", argv[2]);
        return 1;
    }

    const std::vector<psd::Car> cars = detector.detect(image);

    cv::Mat canvas = image.clone();
    std::printf("车辆框 %zu 个:\n", cars.size());
    for (const auto& car : cars) {
        const cv::Rect box(cv::Point(static_cast<int>(car.box.x), static_cast<int>(car.box.y)),
                           cv::Point(static_cast<int>(car.box.x + car.box.width),
                                     static_cast<int>(car.box.y + car.box.height)));
        cv::rectangle(canvas, box, cv::Scalar(0, 255, 0), 2);
        char label[32];
        std::snprintf(label, sizeof(label), "%.2f", car.score);
        cv::putText(canvas, label, cv::Point(box.x, std::max(12, box.y - 4)),
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1);
        std::printf("  score=%.3f  %d,%d %dx%d\n", car.score, box.x, box.y, box.width,
                    box.height);
    }

    const char* outPath = argc >= 4 ? argv[3] : "model_probe_out.jpg";
    cv::imwrite(outPath, canvas);
    std::printf("结果图: %s\n", outPath);
    return 0;
}
