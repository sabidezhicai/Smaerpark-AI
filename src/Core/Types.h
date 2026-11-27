// Core —— 全局数据结构层
//
// 设计约定：
//   * 物理存储扁平化：ParkingLot 里只有一个 std::vector<Slot>，一条记录 = 一张图 = 一个车位；
//   * 逻辑分组：分组信息放在 Slot::group 字段上，需要"按组"时用 statsOf(group)/groupNames() 查询，
//     不把数据结构做成嵌套容器（避免 group→slot 双层索引，遍历和扩展都更省事）；
//   * 扩展方式为"加字段"，不搞继承；新信息先留字段，算法模块有能力时再填；
//   * 只放数据结构与纯计算，不做 IO、不跑算法、不依赖任何功能模块。
#pragma once

#include <opencv2/core.hpp>

#include <optional>
#include <string>
#include <vector>

namespace psd {

// 车位四边形：四个顶点用归一化坐标（0-1）保存，跨分辨率安全
struct Quad {
    cv::Point2f tl, tr, br, bl;

    // 转成像素坐标（供绘制用）
    std::vector<cv::Point> toPixels(int width, int height) const {
        return {
            cv::Point(cvRound(tl.x * width), cvRound(tl.y * height)),
            cv::Point(cvRound(tr.x * width), cvRound(tr.y * height)),
            cv::Point(cvRound(br.x * width), cvRound(br.y * height)),
            cv::Point(cvRound(bl.x * width), cvRound(bl.y * height)),
        };
    }
};

// 车位状态
enum class SlotState { Unknown, Occupied, Empty };

// 车身主色（分类，便于显示与统计；原始颜色另存 BGR 均值以便扩展）
enum class CarColor { Unknown, White, Black, Gray, Silver, Red, Blue, Green, Yellow, Brown, Other };

// 颜色枚举 -> 英文名（Gui 用 putText，只能画 ASCII）
inline const char* toString(CarColor c) {
    switch (c) {
        case CarColor::White:  return "white";
        case CarColor::Black:  return "black";
        case CarColor::Gray:   return "gray";
        case CarColor::Silver: return "silver";
        case CarColor::Red:    return "red";
        case CarColor::Blue:   return "blue";
        case CarColor::Green:  return "green";
        case CarColor::Yellow: return "yellow";
        case CarColor::Brown:  return "brown";
        case CarColor::Other:  return "other";
        default:               return "unknown";
    }
}

// 一辆被识别到的车（只有车位被占用时才存在）
// 字段按"先能填什么就填什么"的顺序预留：还没实现的模块保持默认值即可。
struct Car {
    // --- 检测 ---
    cv::Rect2f box;                    // 车辆检测框（原图像素坐标）
    float score = 0.f;                 // 检测置信度

    // --- 车牌 ---
    std::string plate;                 // 形如 "VDD 5678"（3 字母 + 4 位数字）
    bool plateMissing = false;         // true = 显示「获取信息失败」

    // --- 颜色 ---
    CarColor color = CarColor::Unknown; // 主色分类
    cv::Scalar colorBgr{0, 0, 0};       // 代表性车漆像素在原图中的 BGR 均值

    // --- 品牌（车标识别，可选能力）---
    std::string brand;                 // 未识别时为空字符串
};

// 一条车位记录：一张图 = 一个车位
struct Slot {
    // --- 逻辑分组（物理上仍是一条扁平记录）---
    std::string group;                 // 如 "GroupA"

    // --- 标识 ---
    std::string id;                    // 车位编号，如 "A1"（识别失败保留「未知」）
    std::string sourceFile;            // 来源图片路径（结果按图片索引，不按编号索引）

    // --- 几何 ---
    Quad quad;                         // 车位四边形（归一化）
    bool quadDetected = false;         // false = 该图取不到四边形，按已定策略跳过

    // --- 判定 ---
    SlotState state = SlotState::Unknown;

    // --- 检测到的车 ---
    // 整图检测出的所有车辆框（含邻车，未做车位过滤）——由 Occupancy 负责筛选，
    // 筛选后真正占位的车写进下面的 car。
    std::vector<Car> rawDetections;

    // --- 停在里面的车（空位为 nullopt）---
    std::optional<Car> car;
};

// 统计口径
struct Stats {
    int total = 0;        // 已完成占用判定的车位数
    int occupied = 0;
    int empty = 0;
    int unknown = 0;      // 坐标检测失败等无法判定的
};

// 整个停车场：扁平存储 + 逻辑分组查询
struct ParkingLot {
    std::vector<Slot> slots;

    // 全部统计
    Stats stats() const {
        Stats s;
        for (const auto& slot : slots) addTo(s, slot);
        return s;
    }

    // 某一组的统计（逻辑分组，不需要嵌套容器）
    Stats statsOf(const std::string& group) const {
        Stats s;
        for (const auto& slot : slots) {
            if (slot.group == group) addTo(s, slot);
        }
        return s;
    }

    // 出现过的组名（按首次出现顺序，便于界面按 A、B 顺序显示）
    std::vector<std::string> groupNames() const {
        std::vector<std::string> names;
        for (const auto& slot : slots) {
            bool seen = false;
            for (const auto& n : names) {
                if (n == slot.group) { seen = true; break; }
            }
            if (!seen) names.push_back(slot.group);
        }
        return names;
    }

private:
    static void addTo(Stats& s, const Slot& slot) {
        switch (slot.state) {
            case SlotState::Occupied: ++s.occupied; ++s.total; break;
            case SlotState::Empty:    ++s.empty;    ++s.total; break;
            default:                  ++s.unknown; break;
        }
    }
};

}  // namespace psd
