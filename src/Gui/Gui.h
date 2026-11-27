// Gui —— 窗口界面层（OpenCV HighGUI，不用 Qt）
//
// 低耦合约定：
//   * 只依赖 OpenCV 的 core / imgproc，**不 include Core、Geometry 或任何业务模块**；
//   * 只接收"标题 + 若干 label/value 对 + 按钮可用状态"这类纯展示数据，不认识
//     ParkingLot / Slot / Quad 等业务类型；
//   * 负责生成预览、绘制工具栏并把鼠标坐标翻译成动作。
//     动作由 ParkingWindow 处理。
//
// 布局约定：调用方把图片贴在画布的 [kTopBar, rows-kBottomBar) 区间内，
// 这样工具栏不会压住图片（例如车位近端那条白线）。
#pragma once

#include <opencv2/core.hpp>

#include <string>
#include <utility>
#include <vector>

namespace psd {

// 统一配色：Gui 画工具栏、ParkingWindow 画车位叠加层，都用这一套，
// 避免两处各写一份颜色导致视觉不一致。
namespace style {
inline const cv::Scalar bar{28, 28, 28};
inline const cv::Scalar text{238, 238, 238};
inline const cv::Scalar dim{150, 150, 150};
inline const cv::Scalar accent{120, 220, 120};   // 正常 / 成功
inline const cv::Scalar alert{70, 70, 230};      // 失败 / 警示
inline const cv::Scalar background{20, 20, 20};  // 画布底色
inline const cv::Scalar button{62, 62, 62};
inline const cv::Scalar buttonHover{88, 88, 88};
inline const cv::Scalar buttonDisabled{40, 40, 40};
inline const cv::Scalar border{110, 110, 110};
}  // namespace style

enum class Action { None, Prev, Next, Import, Rerun, Quit };

struct GuiState {
    std::string title;      // 顶部主行（左）
    std::string subtitle;   // 顶部次行（左）
    std::string hint;       // 顶部右侧提示

    // 底部统计：label/value 对，由调用方决定显示什么
    std::vector<std::pair<std::string, std::string>> stats;

    int page = 0;
    int pages = 0;
    bool canPrev = false;
    bool canNext = false;
    bool canImport = true;
    bool canRerun = false;

    cv::Point hover{-1, -1};   // 鼠标位置，用于按钮高亮
};

class Gui {
public:
    static constexpr int kTopBar = 48;
    static constexpr int kBottomBar = 66;
    static constexpr int kMinCanvasWidth = 860;

    static cv::Mat makePreview(const cv::Mat& image);
    // 把顶部信息条与底部按钮条画到画布上
    void draw(cv::Mat& canvas, const GuiState& state) const;

    // 鼠标坐标命中哪个按钮（未命中或按钮禁用则返回 Action::None）
    Action hitTest(const cv::Mat& canvas, cv::Point pt, const GuiState& state) const;

private:
    static cv::Rect buttonRect(const cv::Mat& canvas, int index);
    static const char* buttonLabel(int index);
};

}  // namespace psd
