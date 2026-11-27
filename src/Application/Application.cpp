#include "Application/Application.h"

#include "Color/CarColorClassifier.h"
#include "Geometry/QuadDetector.h"
#include "Gui/ImagePicker.h"
#include "Ocr/PlateReader.h"
#include "Ocr/SlotIdReader.h"
#include "Storage/GroupCache.h"
#include "Storage/ImageLibrary.h"

#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <utility>

#ifdef _WIN32
#include <windows.h>   // NOMINMAX 由 CMake 的 project_options 统一提供
#endif

namespace fs = std::filesystem;

namespace psd {
namespace {

bool expectedSlotId(const std::string& id) {
    return id.size() == 2 && (id[0] == 'A' || id[0] == 'B') && id[1] >= '1' && id[1] <= '5';
}

}  // namespace

Application& Application::instance() {
    static Application app;
    return app;
}

// ---------------------------------------------------------------- 生命周期
// main 只驱动这三步：init() → while(update()) → destroy()

bool Application::init(int argc, char** argv) {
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
    cv::setMouseCallback(kWindowTitle, &Application::onMouse, this);

    running_ = true;
    framesLeft_ = selftest_ ? 3 : -1;
    return true;
}

void Application::printAnalysis() const {
    int quadOk = 0;
    int boxes = 0;
    for (const auto& slot : lot_.slots) {
        if (slot.quadDetected) ++quadOk;
        boxes += static_cast<int>(slot.rawDetections.size());
    }
    for (const auto& name : lot_.groupNames()) {
        const Stats s = lot_.statsOf(name);
        std::printf("  %-8s 已判定 %d：占用 %d / 空置 %d / 未判定 %d\n",
                    name.c_str(), s.total, s.occupied, s.empty, s.unknown);
    }
    const Stats all = lot_.stats();
    std::printf("图片 %zu 张：四边形检测成功 %d，失败 %zu\n", pages_.size(), quadOk,
                pages_.size() - quadOk);
    if (detector_.ready()) {
        std::printf("车辆检测：整图共 %d 个框（含邻车）\n", boxes);
    }
    std::printf("占用判定：总 %d / 占用 %d / 空置 %d / 未判定 %d\n", all.total, all.occupied,
                all.empty, all.unknown);

    // 逐图清单：方便对照验收基准（GA4 / GB2 / GB5 应为空置）
    std::printf("\n  %-12s %-8s %-4s %s\n", "图片", "组", "框", "判定");
    for (const auto& slot : lot_.slots) {
        const char* stateName = slot.state == SlotState::Occupied ? "occupied"
                                : slot.state == SlotState::Empty  ? "empty"
                                                                  : "unknown";
        char detail[32] = "";
        if (slot.car) {
            std::snprintf(detail, sizeof(detail), " (%.2f)", slot.car->score);
        }
        std::printf("  %-12s %-8s %-4zu %s%s\n",
                    fs::u8path(slot.sourceFile).filename().u8string().c_str(), slot.group.c_str(),
                    slot.rawDetections.size(), stateName, detail);
    }
    std::printf("\n");
}

bool Application::update() {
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

void Application::destroy() {
    if (selftest_) {
        cv::imwrite("selftest_frame.png", frame_);
        std::printf("[selftest] 画面已存为 selftest_frame.png\n");
    }
    cv::destroyWindow(kWindowTitle);
}

fs::path Application::findAsset(const fs::path& relative) {
    std::error_code ec;

    // 从这两个起点分别向上找：当前工作目录、可执行文件所在目录
    std::vector<fs::path> starts;
    starts.push_back(fs::current_path(ec));
#ifdef _WIN32
    wchar_t exePath[MAX_PATH] = {0};
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) > 0) {
        starts.push_back(fs::path(exePath).parent_path());
    }
#endif

    for (const auto& start : starts) {
        if (start.empty()) continue;
        for (fs::path dir = start;; dir = dir.parent_path()) {
            const fs::path candidate = dir / relative;
            if (fs::exists(candidate, ec)) return candidate;
            if (dir == dir.parent_path()) break;   // 已到盘符根
        }
    }
    return {};
}

fs::path Application::loadModel() {
    detector_ = Detector{};
    const fs::path modelPath = findAsset("models/yolov8n-det-fp32.onnx");
    if (modelPath.empty()) {
        std::printf("找不到 models/yolov8n-det-fp32.onnx，跳过车辆检测\n");
        return {};
    }
    try {
        if (detector_.load(modelPath.string())) {
            std::printf("模型已加载: %s\n", modelPath.filename().string().c_str());
            return modelPath;
        }
    } catch (const cv::Exception& e) {
        std::printf("模型加载失败，跳过车辆检测: %s\n", e.err.c_str());
    }
    return {};
}

void Application::refreshAnalysis(bool force) {
    const auto modelPath = loadModel();
    lot_.slots.clear();
    pages_.clear();
    current_ = 0;

    std::error_code ec;
    const fs::path imageRoot = findAsset("Image");
    if (imageRoot.empty()) {
        std::printf("找不到 Image 目录（当前工作目录: %s）\n",
                    fs::current_path(ec).string().c_str());
        return;
    }
    std::printf("图片目录: %s\n", imageRoot.u8string().c_str());

    const auto dirs = listImageGroups(imageRoot, ec);
    if (ec) {
        std::printf("无法读取图片目录: %s\n", imageRoot.u8string().c_str());
        return;
    }

    const GroupCache cache(imageRoot.parent_path(), modelPath);
    for (const auto& dir : dirs) loadGroup(dir, cache, force);
    cache.removeDeletedGroups(dirs);
    printAnalysis();
}

void Application::loadGroup(const fs::path& dir, const GroupCache& cache, bool force) {
    const auto group = dir.filename();
    const auto groupName = group.u8string();
    std::error_code ec;
    const auto files = listGroupImages(dir, ec);
    if (ec) {
        std::printf("无法读取分组: %s\n", groupName.c_str());
        return;
    }
    const auto stamps = cache.available() ? cache.fingerprint(files) : std::nullopt;
    auto cached = !force && stamps ? cache.load(group, *stamps) : std::nullopt;
    std::printf("  %s %s\n", cached ? "缓存命中" : "重新分析", groupName.c_str());

    QuadDetector geometry;
    const CarColorClassifier colorClassifier;
    const SlotIdReader slotIdReader;
    const PlateReader plateReader;
    std::vector<Slot> results;
    results.reserve(files.size());
    bool cacheable = stamps.has_value() && !cached;
    for (size_t i = 0; i < files.size(); ++i) {
        const auto& file = files[i];
        Slot slot = cached ? std::move((*cached)[i]) : Slot{};
        slot.group = groupName;
        slot.sourceFile = file.generic_u8string();

        const cv::Mat image = readParkingImage(file);
        if (image.empty()) {
            cacheable = false;
            std::printf("读图失败: %s\n", slot.sourceFile.c_str());
            continue;
        }

        const auto quad = geometry.detect(image);
        slot.quadDetected = quad.has_value();
        if (quad) {
            slot.quad = *quad;
            if (!cached) slot.id = slotIdReader.read(image, *quad).value_or("未知");
        } else {
            slot.id = "未知";
            slot.state = SlotState::Unknown;
            slot.car.reset();
            slot.rawDetections.clear();
            std::printf("坐标检测失败，跳过: %s\n", slot.sourceFile.c_str());
        }

        if (slot.id != "未知" && !expectedSlotId(slot.id)) {
            std::printf("车位编号超出预设清单: %s (%s)\n",
                        slot.id.c_str(), file.filename().u8string().c_str());
        }

        // 命中缓存的分组只需要恢复渲染用的四边形。
        if (!cached && quad && detector_.ready()) {
            try {
                slot.rawDetections = detector_.detect(image);
                const auto judgement = judge_.decide(slot, image.size());
                slot.state = judgement.state;
                slot.car = judgement.car;
            } catch (const cv::Exception& e) {
                cacheable = false;
                std::printf("车辆检测失败: %s (%s)\n", slot.sourceFile.c_str(), e.err.c_str());
            }
        }

        if (!cached && slot.car) {
            const auto result = colorClassifier.classify(image, slot.car->box);
            slot.car->color = result.color;
            slot.car->colorBgr = result.colorBgr;
            const auto plate = plateReader.read(image, slot.car->box);
            slot.car->plate = plate.value_or("");
            slot.car->plateMissing = !plate.has_value();
        }

        pages_.push_back({Gui::makePreview(image), lot_.slots.size() + results.size()});
        results.push_back(std::move(slot));
    }
    if (cacheable && !cache.save(group, *stamps, results)) {
        std::printf("无法写入分组缓存: %s\n", groupName.c_str());
    }
    lot_.slots.insert(lot_.slots.end(), std::make_move_iterator(results.begin()),
                      std::make_move_iterator(results.end()));
}

void Application::importImage() {
    const auto source = chooseParkingImage();
    if (source.empty()) return;

    auto imageRoot = findAsset("Image");
    if (imageRoot.empty()) {
        const auto projectFile = findAsset("CMakePresets.json");
        if (projectFile.empty()) {
            importError_ = "Import failed: cannot locate the project image folder.";
            return;
        }
        imageRoot = projectFile.parent_path() / "Image";
    }

    std::error_code error;
    const auto imported = importParkingImage(source, imageRoot, error);
    if (imported.empty()) {
        importError_ = error == std::errc::invalid_argument
            ? "Import failed: select a readable JPG or PNG."
            : "Import failed: cannot save the photo.";
        return;
    }

    importError_.clear();
    refreshAnalysis(false);
    const auto importedPath = imported.generic_u8string();
    const auto page = std::find_if(pages_.begin(), pages_.end(), [&](const Page& entry) {
        return lot_.slots[entry.slot].sourceFile == importedPath;
    });
    if (page != pages_.end()) current_ = static_cast<size_t>(page - pages_.begin());
}

void Application::rerun() {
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

GuiState Application::buildGuiState() const {
    GuiState state;
    state.pages = static_cast<int>(pages_.size());
    state.page = static_cast<int>(current_);
    state.canPrev = !rerunning_ && state.pages > 1;
    state.canNext = !rerunning_ && state.pages > 1;
    state.canImport = !rerunning_;
    state.canRerun = !rerunning_;
    state.hint = "keys: I/N/P/R/Q";
    state.hover = hover_;

    const auto stats = lot_.stats();
    state.stats = {
        {"Total", std::to_string(stats.total)},
        {"Occupied", std::to_string(stats.occupied)},
        {"Empty", std::to_string(stats.empty)},
    };

    if (rerunning_) {
        state.title = "Rerunning all groups...";
        return state;
    }

    if (pages_.empty()) {
        state.title = "no images under Image/";
        state.subtitle = importError_;
        return state;
    }

    const Page& page = pages_[current_];
    const Slot& slot = lot_.slots[page.slot];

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
    if (!detector_.ready()) {
        state.subtitle = "quad: " + std::string(slot.quadDetected ? "ok" : "FAILED") +
                         "   detector: not loaded";
    }
    if (!importError_.empty()) state.subtitle = importError_;
    return state;
}

void Application::composeFrame() {
    if (pages_.empty()) {
        frame_ = cv::Mat(360, Gui::kMinCanvasWidth, CV_8UC3, style::background);
        state_ = buildGuiState();
        gui_.draw(frame_, state_);
        return;
    }

    const Page& page = pages_[current_];
    const Slot& slot = lot_.slots[page.slot];

    // 画布 = 图片 + 顶部/底部工具栏，工具栏不压住图片内容
    const int w = page.image.cols;
    const int h = page.image.rows;
    const int frameWidth = std::max(w, Gui::kMinCanvasWidth);
    frame_ = cv::Mat(h + Gui::kTopBar + Gui::kBottomBar, frameWidth, CV_8UC3, style::background);
    const cv::Rect imageArea((frameWidth - w) / 2, Gui::kTopBar, w, h);
    page.image.copyTo(frame_(imageArea));
    drawSlotOverlay(slot, imageArea);

    state_ = buildGuiState();
    gui_.draw(frame_, state_);
}

// 把车位四边形画到 frame_ 上：占用＝红、空置＝绿、未判定＝灰（失败另附文字）
void Application::drawSlotOverlay(const Slot& slot, const cv::Rect& imageArea) {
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

void Application::handleAction(Action action) {
    switch (action) {
        case Action::Prev:
            importError_.clear();
            if (!pages_.empty()) current_ = (current_ + pages_.size() - 1) % pages_.size();
            break;
        case Action::Next:
            importError_.clear();
            if (!pages_.empty()) current_ = (current_ + 1) % pages_.size();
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

void Application::handleKey(int key) {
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

void Application::onMouse(int event, int x, int y, int, void* userdata) {
    auto* self = static_cast<Application*>(userdata);
    const cv::Point pt(x, y);

    if (event == cv::EVENT_MOUSEMOVE) {
        self->hover_ = pt;
    } else if (event == cv::EVENT_LBUTTONDOWN) {
        self->hover_ = pt;
        self->pending_ = self->gui_.hitTest(self->frame_, pt, self->state_);
    }
}

}  // namespace psd
