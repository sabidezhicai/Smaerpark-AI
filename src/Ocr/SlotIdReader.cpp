#include "Ocr/SlotIdReader.h"
#include "Ocr/GlyphMatcher.h"

#include <opencv2/geometry/2d.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace psd {
namespace {

constexpr int kSide = 320;
cv::Mat numberMask(const cv::Mat& image, const Quad& quad) {
    const cv::Point2f points[] = {quad.tl, quad.tr, quad.br, quad.bl};
    cv::Point2f source[4];
    for (size_t i = 0; i < 4; ++i) {
        source[i] = {points[i].x * image.cols, points[i].y * image.rows};
    }
    // The crop excludes the painted boundary lines and the far part of the slot.
    const cv::Point2f target[] = {{0, 0}, {kSide, 0}, {kSide, kSide}, {0, kSide}};
    const auto transform = cv::getPerspectiveTransform(source, target);
    cv::Mat gray, rectified, blurred, contrast, mask;
    cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    cv::warpPerspective(gray, rectified, transform, {kSide, kSide});
    const cv::Rect nearCenter(64, 234, 192, 82);
    cv::GaussianBlur(rectified(nearCenter), blurred, {3, 3}, 0.0);
    // Subtract the local pavement brightness before separating the painted letters.
    cv::morphologyEx(blurred, contrast, cv::MORPH_TOPHAT,
                     cv::getStructuringElement(cv::MORPH_RECT, {21, 21}));
    const double otsu = cv::threshold(contrast, mask, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
    if (otsu < 10.0) cv::threshold(contrast, mask, 10, 255, cv::THRESH_BINARY);
    return mask;
}

struct Component {
    cv::Rect box;
    ocr::GlyphMatch letter;
    ocr::GlyphMatch digit;
};

bool canPair(const cv::Rect& left, const cv::Rect& right, int cropWidth) {
    const double height = std::max(left.height, right.height);
    const int gap = right.x - (left.x + left.width);
    const double center = (left.x + right.x + right.width) / 2.0;
    return std::min(left.height, right.height) >= 0.72 * height &&
           std::abs(left.y - right.y) <= 0.20 * height &&
           std::abs(left.br().y - right.br().y) <= 0.20 * height &&
           gap >= 0 && gap <= 0.60 * height &&
           std::abs(center - cropWidth / 2.0) <= 0.22 * cropWidth;
}

}  // namespace

std::optional<std::string> SlotIdReader::read(const cv::Mat& image, const Quad& quad) const {
    if (image.empty() || image.type() != CV_8UC3) return std::nullopt;
    const auto mask = numberMask(image, quad);
    cv::Mat labels, stats, centroids;
    const int count = cv::connectedComponentsWithStats(mask, labels, stats, centroids);
    std::vector<Component> components;
    for (int i = 1; i < count; ++i) {
        const int* data = stats.ptr<int>(i);
        const cv::Rect box(data[cv::CC_STAT_LEFT], data[cv::CC_STAT_TOP],
                           data[cv::CC_STAT_WIDTH], data[cv::CC_STAT_HEIGHT]);
        if (box.height < 13 || box.height > 54 || box.width < 3 ||
            box.width > 1.60 * box.height || box.y < 2 || box.br().y >= mask.rows ||
            data[cv::CC_STAT_AREA] < 0.22 * box.area()) {
            continue;
        }
        cv::Mat glyph;
        cv::compare(labels(box), i, glyph, cv::CMP_EQ);
        components.push_back({box, ocr::matchGlyph(glyph, ocr::GlyphKind::Letter),
                              ocr::matchGlyph(glyph, ocr::GlyphKind::Digit)});
    }

    double bestScore = 0.0;
    std::optional<std::string> result;
    for (const auto& left : components) {
        if (left.letter.value == '\0') continue;
        for (const auto& right : components) {
            if (right.digit.value == '\0' || !canPair(left.box, right.box, mask.cols)) continue;
            const double center = (left.box.x + right.box.br().x) / 2.0;
            const double offset = std::abs(center - mask.cols / 2.0) / mask.cols;
            const double score = left.letter.score + right.digit.score - offset;
            if (score > bestScore) {
                bestScore = score;
                result = std::string{left.letter.value, right.digit.value};
            }
        }
    }
    return result;
}

}  // namespace psd
