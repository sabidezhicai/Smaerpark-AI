#include "Application/Application.h"

#include "Color/CarColorClassifier.h"
#include "Geometry/QuadDetector.h"
#include "Occupancy/OccupancyJudge.h"
#include "Ocr/PlateReader.h"
#include "Ocr/SlotIdReader.h"
#include "Storage/GroupCache.h"
#include "Storage/ImageLibrary.h"

#include <cstdio>
#include <filesystem>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>   // NOMINMAX 由 CMake 的 project_options 统一提供
#endif

namespace fs = std::filesystem;

namespace psd {
namespace {

constexpr auto kVehicleModel = "models/yolov8n-det-fp32.onnx";

bool expectedSlotId(const std::string& id) {
    return id.size() == 2 && (id[0] == 'A' || id[0] == 'B') && id[1] >= '1' && id[1] <= '5';
}

std::optional<std::string> readSlotId(const cv::Mat& image) {
    const auto quad = QuadDetector{}.detect(image);
    return quad ? SlotIdReader{}.read(image, *quad) : std::nullopt;
}

using PhotoIndex = std::unordered_map<std::string, std::vector<fs::path>>;

std::optional<PhotoIndex> indexPhotos(const fs::path& imageRoot, const GroupCache& cache) {
    std::error_code error;
    const auto groups = listImageGroups(imageRoot, error);
    if (error) return std::nullopt;

    PhotoIndex index;
    for (const auto& group : groups) {
        const auto photos = listGroupImages(group, error);
        if (error) return std::nullopt;

        const auto stamps = cache.available() ? cache.fingerprint(photos) : std::nullopt;
        const auto cached = stamps ? cache.load(group, *stamps) : std::nullopt;
        for (std::size_t i = 0; i < photos.size(); ++i) {
            const auto id = cached ? std::optional<std::string>{(*cached)[i].id}
                                   : readSlotId(readParkingImage(photos[i]));
            if (id && !id->empty() && *id != "未知") index[*id].push_back(photos[i]);
        }
    }
    return index;
}

}  // namespace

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
    std::printf("图片 %zu 张：四边形检测成功 %d，失败 %zu\n", lot_.slots.size(), quadOk,
                lot_.slots.size() - quadOk);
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
    const fs::path modelPath = findAsset(kVehicleModel);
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

void Application::refreshAnalysis(bool force, const PhotoCallback& onPhoto) {
    const auto modelPath = loadModel();
    lot_.slots.clear();
    skippedPhotoCount_ = 0;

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
    for (const auto& dir : dirs) loadGroup(dir, cache, force, onPhoto);
    cache.removeDeletedGroups(dirs);
    printAnalysis();
}

void Application::loadGroup(const fs::path& dir, const GroupCache& cache, bool force,
                            const PhotoCallback& onPhoto) {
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
    const OccupancyJudge judge;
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
            ++skippedPhotoCount_;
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
                const auto judgement = judge.decide(slot, image.size());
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

        if (onPhoto) onPhoto(slot.sourceFile, image);
        results.push_back(std::move(slot));
    }
    if (cacheable && !cache.save(group, *stamps, results)) {
        std::printf("无法写入分组缓存: %s\n", groupName.c_str());
    }
    lot_.slots.insert(lot_.slots.end(), std::make_move_iterator(results.begin()),
                      std::make_move_iterator(results.end()));
}

Application::ImportResult Application::importImage(const fs::path& source) const {
    return importImages({source}).front();
}

std::vector<Application::ImportResult> Application::importImages(const std::vector<fs::path>& sources) const {
    if (sources.empty()) return {};

    auto imageRoot = findAsset("Image");
    const bool libraryExists = !imageRoot.empty();
    if (!libraryExists) {
        const auto projectFile = findAsset("CMakePresets.json");
        if (projectFile.empty()) {
            return std::vector<ImportResult>(sources.size(), {{}, ImportError::ImageRootMissing});
        }
        imageRoot = projectFile.parent_path() / "Image";
    }

    const GroupCache cache(imageRoot.parent_path(), findAsset(kVehicleModel));
    auto photosById = libraryExists ? indexPhotos(imageRoot, cache) : std::optional<PhotoIndex>{PhotoIndex{}};
    std::vector<ImportResult> results;
    results.reserve(sources.size());
    for (const auto& source : sources) {
        const cv::Mat image = readParkingImage(source);
        if (image.empty()) {
            results.push_back({{}, ImportError::InvalidImage});
            continue;
        }

        const auto id = readSlotId(image);
        fs::path previous;
        if (id) {
            if (!photosById) {
                results.push_back({{}, ImportError::SaveFailed});
                continue;
            }
            const auto match = photosById->find(*id);
            if (match != photosById->end()) {
                if (match->second.size() > 1) {
                    results.push_back({{}, ImportError::AmbiguousSlot});
                    continue;
                }
                previous = match->second.front();
            }
        }

        const auto imported = previous.empty() ? appendParkingImage(source, imageRoot)
                                               : replaceParkingImage(source, previous);
        if (imported.empty()) {
            results.push_back({{}, ImportError::SaveFailed});
            continue;
        }
        if (id) (*photosById)[*id] = {imported};
        results.push_back({imported, ImportError::None});
    }
    return results;
}

bool Application::deleteImage(const fs::path& file) const {
    const auto imageRoot = findAsset("Image");
    return !imageRoot.empty() && removeParkingImage(file, imageRoot);
}

}  // namespace psd
