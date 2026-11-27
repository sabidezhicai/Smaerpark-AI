#pragma once

#include "Gui/Gui.h"

#include <opencv2/core.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace psd {

class Application;
struct Slot;

// HighGUI 窗口、操作和展示状态。
class ParkingWindow final {
public:
    explicit ParkingWindow(Application& application) : application_(application) {}

    void init(int argc, char** argv);
    bool update();
    void destroy();

private:
    void refreshAnalysis(bool force);
    void importImage();
    void rerun();
    void composeFrame();
    void drawSlotOverlay(const Slot& slot, const cv::Rect& imageArea);
    GuiState buildGuiState() const;
    void handleAction(Action action);
    void handleKey(int key);
    static void onMouse(int event, int x, int y, int flags, void* userdata);

    static constexpr const char* kWindowTitle = "Parking Slot Detector";

    Application& application_;
    std::vector<cv::Mat> previews_;
    std::size_t current_ = 0;
    cv::Mat frame_;
    std::string importError_;
    Gui gui_;
    GuiState state_;
    cv::Point hover_{-1, -1};
    Action pending_ = Action::None;
    bool running_ = false;
    bool rerunning_ = false;
    bool selftest_ = false;
    int framesLeft_ = -1;
};

}  // namespace psd
