// Application —— 编排照片导入、分组分析和缓存。
#pragma once

#include "Core/Types.h"
#include "Detection/Detector.h"

#include <opencv2/core.hpp>

#include <cstddef>
#include <filesystem>
#include <functional>

namespace psd {

class GroupCache;

class Application final {
public:
    enum class ImportError { None, ImageRootMissing, InvalidImage, AmbiguousSlot, SaveFailed };

    struct ImportResult {
        std::filesystem::path file;
        ImportError error = ImportError::None;
    };

    // 每条车位记录对应一张已解码照片，回调顺序与 lot().slots 一致。
    using PhotoCallback = std::function<void(const cv::Mat&)>;
    void refreshAnalysis(bool force, const PhotoCallback& onPhoto = {});
    ImportResult importImage(const std::filesystem::path& source) const;

    const ParkingLot& lot() const { return lot_; }
    bool detectorReady() const { return detector_.ready(); }
    std::size_t skippedPhotoCount() const { return skippedPhotoCount_; }

private:
    std::filesystem::path loadModel();
    void loadGroup(const std::filesystem::path& dir, const GroupCache& cache, bool force,
                   const PhotoCallback& onPhoto);
    void printAnalysis() const;

    // 定位项目内的资源（Image 目录、models/*.onnx）：
    // 从当前工作目录和 exe 所在目录分别向上找，这样从 VS 启动也能找到。
    static std::filesystem::path findAsset(const std::filesystem::path& relative);

    ParkingLot lot_;
    Detector detector_;
    std::size_t skippedPhotoCount_ = 0;
};

}  // namespace psd
