// Application —— 应用程序单例
//
// 编排图片分析、缓存和界面交互。几何、推理、判定与持久化由各模块完成。
#pragma once

#include "Core/Types.h"
#include "Detection/Detector.h"
#include "Gui/Gui.h"
#include "Occupancy/OccupancyJudge.h"

#include <opencv2/core.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace psd {

class GroupCache;

class Application final {
public:
    static Application& instance();

    // 单例不允许被复制或伪造第二个
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // 生命周期由 main 驱动：init() → while(update()) → destroy()。
    // 控制流留在 main 里；Application 只负责每一步内部做什么，
    // 这样 main 不会碰到 OpenCV / 界面细节（低耦合）。
    bool init(int argc, char** argv);   // false = 初始化失败
    bool update();                      // 处理一帧；false = 该退出
    void destroy();                     // 收尾（自检截图、关窗口）

private:
    Application() = default;

    // 一张图 + 它对应的车位记录下标（ParkingLot 物理上是一个扁平 vector）
    struct Page {
        cv::Mat image;
        size_t slot = 0;
    };

    std::filesystem::path loadModel();
    void refreshAnalysis(bool force);
    void loadGroup(const std::filesystem::path& dir, const GroupCache& cache, bool force);
    void printAnalysis() const;
    void importImage();
    void rerun();
    void composeFrame();            // 合成当前画面（图片 + 四边形 + 工具栏）
    void drawSlotOverlay(const Slot& slot, const cv::Rect& imageArea);
    GuiState buildGuiState() const; // 把领域数据翻译成展示数据
    void handleAction(Action action);
    void handleKey(int key);

    // 定位项目内的资源（Image 目录、models/*.onnx）：
    // 从当前工作目录和 exe 所在目录分别向上找，这样从 VS 启动也能找到。
    static std::filesystem::path findAsset(const std::filesystem::path& relative);

    static void onMouse(int event, int x, int y, int flags, void* userdata);

    static constexpr const char* kWindowTitle = "Parking Slot Detector";

    ParkingLot lot_;
    std::vector<Page> pages_;
    size_t current_ = 0;
    cv::Mat frame_;
    std::string importError_;
    Gui gui_;
    Detector detector_;
    OccupancyJudge judge_;
    GuiState state_;            // 最近一帧的展示状态（鼠标命中判定用）
    cv::Point hover_{-1, -1};   // 鼠标位置（悬停高亮用）
    Action pending_ = Action::None;   // 鼠标回调里记下点击，主循环统一处理
    bool running_ = false;
    bool rerunning_ = false;
    bool selftest_ = false;
    int framesLeft_ = -1;       // >0 = 自检模式剩余帧数；-1 = 一直运行
};

}  // namespace psd
