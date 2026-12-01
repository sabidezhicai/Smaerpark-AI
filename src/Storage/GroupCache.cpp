#include "Storage/GroupCache.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <random>
#include <utility>

namespace fs = std::filesystem;

namespace psd {
namespace {

// 分析方式或缓存字段变更时增加版本号。
constexpr int kVersion = 6;

std::optional<GroupCache::FileStamp> stamp(const fs::path& file, const fs::path& relative) {
    std::error_code ec;
    const auto modified = fs::last_write_time(file, ec);
    if (ec) return std::nullopt;
    const auto size = fs::file_size(file, ec);
    if (ec) return std::nullopt;
    return GroupCache::FileStamp{relative.generic_u8string(),
                                 modified.time_since_epoch().count(), size};
}

std::optional<std::uint64_t> hashPhoto(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) return std::nullopt;

    // FNV-1a 区分路径、大小和修改时间相同的换照。
    std::uint64_t hash = 14695981039346656037ULL;
    std::array<char, 8192> buffer;
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        for (std::streamsize i = 0, count = input.gcount(); i < count; ++i) {
            hash ^= static_cast<unsigned char>(buffer[i]);
            hash *= 1099511628211ULL;
        }
    }
    if (!input.eof() || input.bad()) return std::nullopt;
    return hash;
}

bool readStamp(std::istream& input, const GroupCache::FileStamp& expected) {
    GroupCache::FileStamp stored;
    return (input >> std::quoted(stored.relativePath) >> stored.modified >> stored.size >> stored.contentHash) &&
           stored.relativePath == expected.relativePath && stored.modified == expected.modified &&
           stored.size == expected.size && stored.contentHash == expected.contentHash;
}

void writeStamp(std::ostream& output, const GroupCache::FileStamp& value) {
    output << std::quoted(value.relativePath) << ' ' << value.modified << ' ' << value.size
           << ' ' << value.contentHash << '\n';
}

bool readCar(std::istream& input, Car& car) {
    auto& box = car.box;
    return (input >> box.x >> box.y >> box.width >> box.height >> car.score) &&
           box.width >= 0 && box.height >= 0 && car.score >= 0 && car.score <= 1;
}

void writeCar(std::ostream& output, const Car& car) {
    const auto& box = car.box;
    output << box.x << ' ' << box.y << ' ' << box.width << ' ' << box.height
           << ' ' << car.score << '\n';
}

bool readColor(std::istream& input, Car& car) {
    int color;
    auto& bgr = car.colorBgr;
    if (!(input >> color >> bgr[0] >> bgr[1] >> bgr[2]) ||
        color < static_cast<int>(CarColor::Unknown) || color > static_cast<int>(CarColor::Other)) {
        return false;
    }
    car.color = static_cast<CarColor>(color);
    return true;
}

void writeColor(std::ostream& output, const Car& car) {
    const auto& bgr = car.colorBgr;
    output << static_cast<int>(car.color) << ' ' << bgr[0] << ' ' << bgr[1] << ' ' << bgr[2] << '\n';
}

}  // namespace

GroupCache::GroupCache(fs::path projectRoot, const fs::path& modelPath)
    : projectRoot_(std::move(projectRoot)), directory_(projectRoot_ / "cache" / "groups") {
    if (!modelPath.empty()) model_ = stamp(modelPath, modelPath.filename());
}

fs::path GroupCache::cacheFile(const fs::path& group) const {
    auto file = directory_ / group.filename();
    file += ".txt";
    return file;
}

std::optional<std::vector<GroupCache::FileStamp>> GroupCache::fingerprint(
    const std::vector<fs::path>& files) const {
    std::vector<FileStamp> result;
    result.reserve(files.size());
    for (const auto& file : files) {
        auto entry = stamp(file, file.lexically_relative(projectRoot_));
        if (!entry) return std::nullopt;
        const auto hash = hashPhoto(file);
        if (!hash) return std::nullopt;
        entry->contentHash = *hash;
        result.push_back(std::move(*entry));
    }
    return result;
}

std::optional<std::vector<Slot>> GroupCache::load(const fs::path& group,
                                                  const std::vector<FileStamp>& files) const {
    if (!model_) return std::nullopt;
    std::ifstream input(cacheFile(group));
    input.imbue(std::locale::classic());
    std::string field;
    int version;
    size_t count;
    if (!(input >> field >> version) || field != "version" || version != kVersion ||
        !readStamp(input, *model_) || !(input >> count) || count != files.size()) {
        return std::nullopt;
    }

    std::vector<Slot> slots;
    slots.reserve(count);
    for (const auto& file : files) {
        Slot slot;
        int state;
        size_t boxes;
        if (!readStamp(input, file) || !(input >> state >> boxes >> std::quoted(slot.id)) ||
            state < static_cast<int>(SlotState::Unknown) ||
            state > static_cast<int>(SlotState::Empty)) return std::nullopt;
        slot.state = static_cast<SlotState>(state);
        for (size_t i = 0; i < boxes; ++i) {
            Car car;
            if (!readCar(input, car)) return std::nullopt;
            slot.rawDetections.push_back(car);
        }
        if (slot.state == SlotState::Occupied) {
            Car car;
            if (!readCar(input, car) || !readColor(input, car) ||
                !(input >> car.plateMissing >> std::quoted(car.plate))) {
                return std::nullopt;
            }
            slot.car = car;
        }
        slots.push_back(std::move(slot));
    }
    return slots;
}

bool GroupCache::save(const fs::path& group, const std::vector<FileStamp>& files,
                      const std::vector<Slot>& slots) const {
    if (!model_ || files.size() != slots.size()) return false;
    std::error_code ec;
    fs::create_directories(directory_, ec);
    if (ec) return false;

    const auto file = cacheFile(group);
    auto temporary = file;
    temporary += "." + std::to_string(std::random_device{}()) + ".tmp";
    std::ofstream output(temporary, std::ios::trunc);
    if (!output) return false;
    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<double>::max_digits10)
           << "version " << kVersion << '\n';
    writeStamp(output, *model_);
    output << files.size() << '\n';
    for (size_t i = 0; i < files.size(); ++i) {
        writeStamp(output, files[i]);
        const auto& slot = slots[i];
        output << static_cast<int>(slot.state) << ' ' << slot.rawDetections.size() << ' '
               << std::quoted(slot.id) << '\n';
        for (const auto& car : slot.rawDetections) writeCar(output, car);
        if (slot.car) {
            writeCar(output, *slot.car);
            writeColor(output, *slot.car);
            output << slot.car->plateMissing << ' ' << std::quoted(slot.car->plate) << '\n';
        }
    }
    output.close();
    if (output) {
        fs::rename(temporary, file, ec);
        if (!ec) return true;
    }
    fs::remove(temporary, ec);
    return false;
}

void GroupCache::removeDeletedGroups(const std::vector<fs::path>& groups) const {
    std::error_code ec;
    for (auto it = fs::directory_iterator(directory_, ec); it != fs::directory_iterator();
         it.increment(ec)) {
        const auto& file = it->path();
        if (file.extension() != ".txt" || !it->is_regular_file(ec)) continue;
        const auto group = file.stem();
        const bool exists = std::any_of(groups.begin(), groups.end(), [&](const auto& dir) {
            return dir.filename() == group;
        });
        if (!exists) fs::remove(file, ec);
    }
}

}  // namespace psd
