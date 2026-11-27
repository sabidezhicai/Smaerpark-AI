// geometry_probe —— 车位四边形检测的批量验证工具（不是产品功能）
//
// 用法：geometry_probe [输出目录]
// 作用：扫描 Image/ 下所有图片，逐张检测四边形，把结果叠加图存盘并打印坐标，
//       方便逐张肉眼确认算法对不对。
#include "Geometry/QuadDetector.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>   // NOMINMAX 由 CMake 的 project_options 统一提供
#endif

namespace fs = std::filesystem;

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    const std::string outDir = argc >= 2 ? argv[1] : "build/geometry";
    fs::create_directories(outDir);

    // Image 目录可能在当前目录、上一级或上两级（从 build\Release 启动时）
    fs::path imageRoot;
    for (const char* candidate : {"Image", "../Image", "../../Image"}) {
        if (fs::is_directory(candidate)) { imageRoot = candidate; break; }
    }
    if (imageRoot.empty()) {
        std::printf("找不到 Image 目录\n");
        return 1;
    }

    std::vector<fs::path> files;
    for (const auto& e : fs::recursive_directory_iterator(imageRoot)) {
        const std::string ext = e.path().extension().string();
        if (ext == ".jpeg" || ext == ".jpg" || ext == ".png") files.push_back(e.path());
    }
    std::sort(files.begin(), files.end());

    psd::QuadDetector detector;
    int okCount = 0;

    std::printf("%-14s %-10s %-6s  %s\n", "图片", "尺寸", "结果", "归一化顶点 (tl / tr / br / bl)");
    for (const auto& path : files) {
        const cv::Mat image = cv::imread(path.string());
        if (image.empty()) {
            std::printf("%-14s 读图失败\n", path.filename().string().c_str());
            continue;
        }

        psd::QuadDebug dbg;
        std::optional<psd::Quad> quad;
        try {
            quad = detector.detect(image, &dbg);
        } catch (const cv::Exception& e) {
            std::printf("%-14s 检测异常于 %s: %s\n", path.filename().string().c_str(),
                        e.func.c_str(), e.err.c_str());
            continue;
        }

        char size[32];
        std::snprintf(size, sizeof(size), "%dx%d", image.cols, image.rows);

        if (!quad) {
            std::printf("%-14s %-10s %-6s\n", path.filename().string().c_str(), size, "失败");
            continue;
        }
        ++okCount;

        std::printf("%-14s %-10s %-6s  (%.3f,%.3f) (%.3f,%.3f) (%.3f,%.3f) (%.3f,%.3f)\n",
                    path.filename().string().c_str(), size, "OK",
                    quad->tl.x, quad->tl.y, quad->tr.x, quad->tr.y,
                    quad->br.x, quad->br.y, quad->bl.x, quad->bl.y);
        std::printf("%-14s cutoff(mid)=%.1f  L(x=%.3f*y+%.1f)  R(x=%.3f*y+%.1f)  farY(mid)=%d nearY(mid)=%d\n",
                    "", dbg.threshold, dbg.leftA, dbg.leftB, dbg.rightA, dbg.rightB,
                    dbg.farY, dbg.nearY);

        // 画四边形 + 顶点
        cv::Mat canvas = image.clone();
        const auto pts = quad->toPixels(image.cols, image.rows);
        for (size_t i = 0; i < pts.size(); ++i) {
            cv::line(canvas, pts[i], pts[(i + 1) % pts.size()], cv::Scalar(0, 255, 0), 3);
            cv::circle(canvas, pts[i], 7, cv::Scalar(0, 0, 255), -1);
        }
        cv::putText(canvas, path.filename().string(), cv::Point(20, 40),
                    cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
        cv::imwrite(outDir + "/" + path.stem().string() + ".jpg", canvas);
    }

    std::printf("\n成功 %d / %d，叠加图输出到 %s\n", okCount, static_cast<int>(files.size()),
                outDir.c_str());
    return okCount == static_cast<int>(files.size()) ? 0 : 1;
}
