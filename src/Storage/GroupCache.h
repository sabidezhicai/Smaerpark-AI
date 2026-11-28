#pragma once

#include "Core/Types.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace psd {

// 每组一个缓存文件。仅保存检测结果，车位四边形仍由 Geometry 提取。
class GroupCache {
public:
    struct FileStamp {
        std::string relativePath;
        std::int64_t modified;
        std::uintmax_t size;
    };

    GroupCache(std::filesystem::path projectRoot, const std::filesystem::path& modelPath);

    bool available() const { return model_.has_value(); }
    std::optional<std::vector<FileStamp>> fingerprint(
        const std::vector<std::filesystem::path>& files) const;
    std::optional<std::vector<Slot>> load(const std::filesystem::path& group,
                                          const std::vector<FileStamp>& files) const;
    bool save(const std::filesystem::path& group, const std::vector<FileStamp>& files,
              const std::vector<Slot>& slots) const;
    bool invalidate(const std::filesystem::path& group) const;
    void removeDeletedGroups(const std::vector<std::filesystem::path>& groups) const;

private:
    std::filesystem::path cacheFile(const std::filesystem::path& group) const;

    std::filesystem::path projectRoot_;
    std::filesystem::path directory_;
    std::optional<FileStamp> model_;
};

}  // namespace psd
