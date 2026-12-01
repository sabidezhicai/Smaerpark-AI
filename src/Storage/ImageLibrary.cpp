#include "Storage/ImageLibrary.h"

#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;

namespace psd {
namespace {

constexpr size_t kGroupCapacity = 5;
constexpr std::string_view kGroupPrefix = "Group";

std::string imageExtension(const fs::path& file) {
    std::string extension = file.extension().u8string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == ".jpg" || extension == ".jpeg" || extension == ".png"
        ? extension : std::string{};
}

bool isNamedGroup(std::string_view name) {
    return name.size() > kGroupPrefix.size() && name.substr(0, kGroupPrefix.size()) == kGroupPrefix &&
           std::all_of(name.begin() + kGroupPrefix.size(), name.end(),
                       [](char c) { return c >= 'A' && c <= 'Z'; });
}

std::pair<size_t, std::string> groupOrder(const fs::path& group) {
    auto name = group.filename().u8string();
    const size_t length = isNamedGroup(name) ? name.size() : std::string::npos;
    return {length, std::move(name)};
}

std::string nextGroupName(std::string name) {
    for (size_t i = name.size(); i > kGroupPrefix.size(); --i) {
        char& letter = name[i - 1];
        if (letter != 'Z') {
            ++letter;
            return name;
        }
        letter = 'A';
    }
    name.insert(kGroupPrefix.size(), 1, 'A');
    return name;
}

}  // namespace

std::vector<fs::path> listImageGroups(const fs::path& imageRoot, std::error_code& error) {
    std::vector<fs::path> groups;
    for (fs::directory_iterator it(imageRoot, error); !error && it != fs::directory_iterator();
         it.increment(error)) {
        if (it->is_directory(error)) groups.push_back(it->path());
    }
    std::sort(groups.begin(), groups.end(), [](const fs::path& a, const fs::path& b) {
        return groupOrder(a) < groupOrder(b);
    });
    return groups;
}

std::vector<fs::path> listGroupImages(const fs::path& group, std::error_code& error) {
    std::vector<fs::path> images;
    for (fs::directory_iterator it(group, error); !error && it != fs::directory_iterator();
         it.increment(error)) {
        if (!imageExtension(it->path()).empty() && it->is_regular_file(error)) {
            images.push_back(it->path());
        }
    }
    std::sort(images.begin(), images.end());
    return images;
}

cv::Mat readParkingImage(const fs::path& file) {
    if (imageExtension(file).empty()) return {};
    // 用 filesystem::path 打开原图，支持 Windows 的中文文件名及目录。
    std::ifstream input(file, std::ios::binary);
    if (!input) return {};
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)),
                                           std::istreambuf_iterator<char>());
    if (bytes.empty()) return {};
    try {
        return cv::imdecode(bytes, cv::IMREAD_COLOR);
    } catch (const cv::Exception&) {
        return {};
    }
}

fs::path appendParkingImage(const fs::path& source, const fs::path& imageRoot) {
    std::error_code error;
    fs::create_directories(imageRoot, error);
    if (error) return {};
    const auto groups = listImageGroups(imageRoot, error);
    if (error) return {};

    std::string name = "GroupA";
    std::vector<fs::path> images;
    const auto latest = std::find_if(groups.rbegin(), groups.rend(), [](const fs::path& group) {
        return isNamedGroup(group.filename().u8string());
    });
    if (latest != groups.rend()) {
        name = latest->filename().u8string();
        images = listGroupImages(*latest, error);
        if (error) return {};
        if (images.size() >= kGroupCapacity) {
            name = nextGroupName(name);
            images.clear();
        }
    }

    const auto group = imageRoot / name;
    const bool created = fs::create_directory(group, error);
    if (error) return {};
    const std::string prefix = "G" + name.substr(kGroupPrefix.size());
    size_t index = images.size();
    std::string stem;
    do {
        stem = prefix + std::to_string(index + 1);
        index = (index + 1) % kGroupCapacity;
    } while (std::any_of(images.begin(), images.end(), [&](const fs::path& file) {
        return file.stem() == stem;
    }));

    const auto target = group / (stem + imageExtension(source));
    if (fs::copy_file(source, target, fs::copy_options::none, error)) return target;
    if (created) {
        std::error_code ignored;
        fs::remove(group, ignored);
    }
    return {};
}

fs::path replaceParkingImage(const fs::path& source, const fs::path& previous) {
    std::error_code error;
    if (fs::equivalent(source, previous, error)) return previous;
    if (error) return {};

    auto target = previous;
    const auto extension = imageExtension(source);
    if (extension != imageExtension(previous)) {
        target.replace_extension(extension);
        if (fs::exists(target, error) || error) return {};
    }

    auto temporary = target;
    temporary += "." + std::to_string(std::random_device{}()) + ".tmp";
    std::error_code ignored;
    if (!fs::copy_file(source, temporary, fs::copy_options::none, error)) {
        if (error != std::errc::file_exists) fs::remove(temporary, ignored);
        return {};
    }
    fs::rename(temporary, target, error);
    if (error) {
        fs::remove(temporary, ignored);
        return {};
    }
    if (target != previous) {
        fs::remove(previous, error);
        if (error) {
            fs::remove(target, ignored);
            return {};
        }
    }
    return target;
}

bool removeParkingImage(const fs::path& file, const fs::path& imageRoot) {
    if (imageExtension(file).empty()) return false;

    std::error_code error;
    const auto group = fs::weakly_canonical(file.parent_path(), error);
    if (error || !fs::equivalent(group.parent_path(), imageRoot, error)) return false;

    const auto target = group / file.filename();
    const auto entry = fs::symlink_status(target, error);
    if (entry.type() == fs::file_type::not_found) return true;
    if (error || (!fs::is_regular_file(entry) && !fs::is_symlink(entry))) return false;

    fs::remove(target, error);
    return !error;
}

}  // namespace psd
