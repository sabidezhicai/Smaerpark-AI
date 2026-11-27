#include "Gui/ParkingWindow.h"

#include "Application/Application.h"
#include "Core/Types.h"
#include "Gui/ImagePicker.h"

#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace psd {

void ParkingWindow::init(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--selftest") == 0) {
            selftest_ = true;
        }
    }

    refreshAnalysis(false);

    cv::namedWindow(kWindowTitle, cv::WINDOW_AUTOSIZE);
    cv::setMouseCallback(kWindowTitle, &ParkingWindow::onMouse, this);

    running_ = true;
    framesLeft_ = selftest_ ? 3 : -1;
}

bool ParkingWindow::update() {
    composeFrame();
    cv::imshow(kWindowTitle, frame_);

    const int key = cv::waitKey(15);   // 约 60 FPS
    if (pending_ != Action::None) {
        const Action action = pending_;
        pending_ = Action::None;
        handleAction(action);
    }
    if (key >= 0) {
        handleKey(key);
    }

    if (!running_) return false;
    if (framesLeft_ > 0 && --framesLeft_ == 0) return false;
    return true;
}

void ParkingWindow::destroy() {
    if (selftest_) {
        cv::imwrite("selftest_frame.png", frame_);
        std::printf("[selftest] 画面已存为 selftest_frame.png\n");
    }
    cv::destroyWindow(kWindowTitle);
}

void ParkingWindow::refreshAnalysis(bool force) {
    previews_.clear();
    current_ = 0;
    application_.refreshAnalysis(force, [this](const cv::Mat& photo) {
        previews_.push_back(Gui::makePreview(photo));
    });
}

void ParkingWindow::importImage() {
    const auto source = chooseParkingImage();
    if (source.empty()) return;

    const auto imported = application_.importImage(source);
    switch (imported.error) {
        case Application::ImportError::ImageRootMissing:
            importError_ = "Import failed: cannot locate the project image folder.";
            return;
        case Application::ImportError::InvalidImage:
            importError_ = "Import failed: select a readable JPG or PNG.";
            return;
        case Application::ImportError::SaveFailed:
            importError_ = "Import failed: cannot save the photo.";
            return;
        case Application::ImportError::None:
            break;
    }

    importError_.clear();
    refreshAnalysis(false);
    const auto importedPath = imported.file.generic_u8string();
    const auto& slots = application_.lot().slots;
    const auto slot = std::find_if(slots.begin(), slots.end(), [&](const Slot& entry) {
        return entry.sourceFile == importedPath;
    });
    if (slot != slots.end()) current_ = static_cast<std::size_t>(slot - slots.begin());
}

void ParkingWindow::rerun() {
    importError_.clear();
    rerunning_ = true;
    composeFrame();
    cv::imshow(kWindowTitle, frame_);
    const int key = cv::waitKey(1);
    if (key == 27 || key == 'q' || key == 'Q') {
        handleAction(Action::Quit);
    } else {
        std::printf("强制重跑所有分组\n");
        refreshAnalysis(true);
    }

    // 重跑期间积压的 R 或翻页键已经过时，只保留退出请求。
    for (int pendingKey = cv::pollKey(); pendingKey >= 0; pendingKey = cv::pollKey()) {
        if (pendingKey == 27 || pendingKey == 'q' || pendingKey == 'Q') {
            handleAction(Action::Quit);
        }
    }
    rerunning_ = false;
}

GuiState ParkingWindow::buildGuiState() const {
    GuiState state;
    state.pages = static_cast<int>(previews_.size());
    state.page = static_cast<int>(current_);
    state.canPrev = !rerunning_ && state.pages > 1;
    state.canNext = !rerunning_ && state.pages > 1;
    state.canImport = !rerunning_;
    state.canRerun = !rerunning_;
    state.hint = "keys: I/N/P/R/Q";
    state.hover = hover_;

    const auto& lot = application_.lot();
    const auto stats = lot.stats();
    state.stats = {
        {"Total", std::to_string(stats.total)},
        {"Occupied", std::to_string(stats.occupied)},
        {"Empty", std::to_string(stats.empty)},
    };

    if (rerunning_) {
        state.title = "Rerunning all groups...";
        return state;
    }

    if (previews_.empty()) {
        state.title = "no images under Image/";
        state.subtitle = importError_;
        return state;
    }

    const Slot& slot = lot.slots[current_];

    // 顶部副标题：几何状态 + 车辆框数 + 判定结果
    const char* stateName = slot.state == SlotState::Occupied ? "occupied"
                            : slot.state == SlotState::Empty  ? "empty"
                                                              : "unknown";
    char subtitle[192];
    if (slot.car) {
        std::snprintf(subtitle, sizeof(subtitle),
                      "quad: %s   vehicles: %d   -> %s (score %.2f)",
                      slot.quadDetected ? "ok" : "FAILED",
                      static_cast<int>(slot.rawDetections.size()), stateName,
                      slot.car->score);
    } else {
        std::snprintf(subtitle, sizeof(subtitle), "quad: %s   vehicles: %d   -> %s",
                      slot.quadDetected ? "ok" : "FAILED",
                      static_cast<int>(slot.rawDetections.size()), stateName);
    }

    state.title = fs::u8path(slot.sourceFile).filename().u8string() + "   [" + slot.group + "]";
    state.subtitle = subtitle;
    if (!application_.detectorReady()) {
        state.subtitle = "quad: " + std::string(slot.quadDetected ? "ok" : "FAILED") +
                         "   detector: not loaded";
    }
    if (!importError_.empty()) state.subtitle = importError_;
    return state;
}

void ParkingWindow::composeFrame() {
    if (previews_.empty()) {
        frame_ = cv::Mat(360, Gui::kMinCanvasWidth, CV_8UC3, style::background);
        state_ = buildGuiState();
        gui_.draw(frame_, state_);
        return;
    }

    const cv::Mat& preview = previews_[current_];
    const Slot& slot = application_.lot().slots[current_];

    // 画布 = 图片 + 顶部/底部工具栏，工具栏不压住图片内容
    const int w = preview.cols;
    const int h = preview.rows;
    const int frameWidth = std::max(w, Gui::kMinCanvasWidth);
    frame_ = cv::Mat(h + Gui::kTopBar + Gui::kBottomBar, frameWidth, CV_8UC3, style::background);
    const cv::Rect imageArea((frameWidth - w) / 2, Gui::kTopBar, w, h);
    preview.copyTo(frame_(imageArea));
    drawSlotOverlay(slot, imageArea);

    state_ = buildGuiState();
    gui_.draw(frame_, state_);
}

// 把车位四边形画到 frame_ 上：占用＝红、空置＝绿、未判定＝灰（失败另附文字）
void ParkingWindow::drawSlotOverlay(const Slot& slot, const cv::Rect& imageArea) {
    if (!slot.quadDetected) {
        cv::putText(frame_, "SLOT GEOMETRY FAILED", cv::Point(24, imageArea.y + 44),
                    cv::FONT_HERSHEY_SIMPLEX, 1.0, style::alert, 2, cv::LINE_AA);
        return;
    }

    const cv::Scalar color = slot.state == SlotState::Occupied ? style::alert
                             : slot.state == SlotState::Empty  ? style::accent
                                                               : style::dim;

    const auto pts = slot.quad.toPixels(imageArea.width, imageArea.height);
    const cv::Point offset = imageArea.tl();
    for (size_t i = 0; i < pts.size(); ++i) {
        const cv::Point a = pts[i] + offset;
        const cv::Point b = pts[(i + 1) % pts.size()] + offset;
        cv::line(frame_, a, b, color, 3);
        cv::circle(frame_, a, 6, style::alert, -1);
    }
}

void ParkingWindow::handleAction(Action action) {
    switch (action) {
        case Action::Prev:
            importError_.clear();
            if (!previews_.empty()) current_ = (current_ + previews_.size() - 1) % previews_.size();
            break;
        case Action::Next:
            importError_.clear();
            if (!previews_.empty()) current_ = (current_ + 1) % previews_.size();
            break;
        case Action::Import:
            importImage();
            break;
        case Action::Rerun:
            rerun();
            break;
        case Action::Quit:
            running_ = false;
            break;
        default:
            break;
    }
}

void ParkingWindow::handleKey(int key) {
    switch (key) {
        case 27:
        case 'q':
        case 'Q': handleAction(Action::Quit); break;
        case 'n':
        case 'N':
        case ' ': handleAction(Action::Next); break;
        case 'p':
        case 'P': handleAction(Action::Prev); break;
        case 'i':
        case 'I': handleAction(Action::Import); break;
        case 'r':
        case 'R': handleAction(Action::Rerun); break;
        default: break;
    }
}

void ParkingWindow::onMouse(int event, int x, int y, int, void* userdata) {
    auto* self = static_cast<ParkingWindow*>(userdata);
    const cv::Point pt(x, y);

    if (event == cv::EVENT_MOUSEMOVE) {
        self->hover_ = pt;
    } else if (event == cv::EVENT_LBUTTONDOWN) {
        self->hover_ = pt;
        self->pending_ = self->gui_.hitTest(self->frame_, pt, self->state_);
    }
}

}  // namespace psd
