#include "Gui/Gui.h"

#include <opencv2/imgproc.hpp>

#include <windows.h>

#include <algorithm>
#include <array>

namespace psd {
namespace {

constexpr int kButtonWidth = 112;
constexpr int kButtonHeight = 40;
constexpr int kButtonGap = 10;
constexpr int kButtonLeft = 18;
constexpr int kButtonTopGap = 13;
constexpr int kButtonCount = 5;

void text(cv::Mat& canvas, const std::string& s, cv::Point at, double scale,
          const cv::Scalar& color) {
    cv::putText(canvas, s, at, cv::FONT_HERSHEY_SIMPLEX, scale, color, 1, cv::LINE_AA);
}

int textWidth(const std::string& s, double scale) {
    return cv::getTextSize(s, cv::FONT_HERSHEY_SIMPLEX, scale, 1, nullptr).width;
}

void centered(cv::Mat& canvas, const cv::Rect& r, const std::string& s,
              const cv::Scalar& color) {
    const double scale = 0.55;
    const cv::Size size = cv::getTextSize(s, cv::FONT_HERSHEY_SIMPLEX, scale, 1, nullptr);
    text(canvas, s,
         cv::Point(r.x + (r.width - size.width) / 2, r.y + (r.height + size.height) / 2 - 1),
         scale, color);
}

}  // namespace

const char* Gui::buttonLabel(int index) {
    static const std::array<const char*, kButtonCount> labels{"PREV", "NEXT", "IMPORT", "RERUN",
                                                             "QUIT"};
    return labels[index];
}

cv::Mat Gui::makePreview(const cv::Mat& image) {
    int maxWidth = 1280;
    int maxHeight = 853;
    RECT workArea{};
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
        maxWidth = std::min(maxWidth, static_cast<int>(workArea.right - workArea.left) - 32);
        maxHeight = std::min(maxHeight, static_cast<int>(workArea.bottom - workArea.top) -
                                        kTopBar - kBottomBar - 48);
    }
    const double scale = std::min(static_cast<double>(maxWidth) / image.cols,
                                  static_cast<double>(maxHeight) / image.rows);
    if (scale >= 1.0) return image;
    cv::Mat preview;
    cv::resize(image, preview,
               {std::max(1, cvRound(image.cols * scale)), std::max(1, cvRound(image.rows * scale))},
               0, 0, cv::INTER_AREA);
    return preview;
}

cv::Rect Gui::buttonRect(const cv::Mat& canvas, int index) {
    const int y = canvas.rows - kBottomBar + kButtonTopGap;
    const int x = kButtonLeft + index * (kButtonWidth + kButtonGap);
    return cv::Rect(x, y, kButtonWidth, kButtonHeight);
}

void Gui::draw(cv::Mat& canvas, const GuiState& state) const {
    // ---- 顶部信息条 ----
    cv::rectangle(canvas, cv::Rect(0, 0, canvas.cols, kTopBar), style::bar, cv::FILLED);
    text(canvas, state.title, cv::Point(18, 22), 0.62, style::text);
    text(canvas, state.subtitle, cv::Point(18, 41), 0.48, style::accent);

    if (!state.hint.empty()) {
        text(canvas, state.hint,
             cv::Point(canvas.cols - textWidth(state.hint, 0.45) - 18, 41), 0.45, style::dim);
    }

    // ---- 底部按钮条 ----
    cv::rectangle(canvas, cv::Rect(0, canvas.rows - kBottomBar, canvas.cols, kBottomBar), style::bar,
                  cv::FILLED);

    const std::array<bool, kButtonCount> enabled{
        state.canPrev, state.canNext, state.canImport, state.canRerun, true};

    for (int i = 0; i < kButtonCount; ++i) {
        const cv::Rect r = buttonRect(canvas, i);
        const bool hovered = enabled[i] && r.contains(state.hover);
        cv::rectangle(canvas, r,
                      !enabled[i] ? style::buttonDisabled : (hovered ? style::buttonHover : style::button),
                      cv::FILLED);
        cv::rectangle(canvas, r, style::border, 1);
        centered(canvas, r, buttonLabel(i), enabled[i] ? style::text : style::dim);
    }

    // ---- 右下角统计（label/value 对，从右往左排）----
    const double scale = 0.5;
    int x = static_cast<int>(canvas.cols) - 18;
    const int y = canvas.rows - kBottomBar + kButtonTopGap + kButtonHeight / 2 + 6;

    for (auto it = state.stats.rbegin(); it != state.stats.rend(); ++it) {
        x -= textWidth(it->second, scale);
        text(canvas, it->second, cv::Point(x, y), scale, style::text);
        x -= 6;

        x -= textWidth(it->first, scale);
        text(canvas, it->first, cv::Point(x, y), scale, style::dim);
        x -= 24;
    }

    // ---- 页码（放在统计左边，空间够才画）----
    const std::string page =
        "page " + std::to_string(state.page + 1) + "/" + std::to_string(state.pages);
    const int buttonsRight = kButtonLeft + kButtonCount * (kButtonWidth + kButtonGap);
    x -= textWidth(page, scale);
    if (x > buttonsRight) {
        text(canvas, page, cv::Point(x, y), scale, style::dim);
    }
}

Action Gui::hitTest(const cv::Mat& canvas, cv::Point pt, const GuiState& state) const {
    const std::array<bool, kButtonCount> enabled{
        state.canPrev, state.canNext, state.canImport, state.canRerun, true};

    for (int i = 0; i < kButtonCount; ++i) {
        if (!enabled[i] || !buttonRect(canvas, i).contains(pt)) continue;
        switch (i) {
            case 0: return Action::Prev;
            case 1: return Action::Next;
            case 2: return Action::Import;
            case 3: return Action::Rerun;
            case 4: return Action::Quit;
            default: return Action::None;
        }
    }
    return Action::None;
}

}  // namespace psd
