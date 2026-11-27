#include "Ocr/SlotIdReader.h"

#include <opencv2/geometry/2d.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>

namespace psd {
namespace {

constexpr int kSide = 320;
constexpr int kGlyphWidth = 24;
constexpr int kGlyphHeight = 36;
constexpr std::string_view kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

cv::Mat normalizeGlyph(const cv::Mat& mask) {
    cv::Mat normalized;
    cv::resize(mask, normalized, {kGlyphWidth, kGlyphHeight}, 0, 0, cv::INTER_AREA);
    cv::threshold(normalized, normalized, 127, 255, cv::THRESH_BINARY);
    return normalized;
}

int holesIn(const cv::Mat& mask) {
    std::vector<std::vector<cv::Point>> contours;
    std::vector<cv::Vec4i> hierarchy;
    cv::findContours(mask, contours, hierarchy, cv::RETR_CCOMP, cv::CHAIN_APPROX_SIMPLE);
    int holes = 0;
    for (size_t i = 0; i < contours.size(); ++i) {
        if (hierarchy[i][3] >= 0 && cv::contourArea(contours[i]) >= 16) ++holes;
    }
    return holes;
}

struct GlyphTemplate {
    cv::Mat mask;
    int ink;
    int holes;
};

GlyphTemplate makeTemplate(const cv::Mat& canvas) {
    auto mask = normalizeGlyph(canvas(cv::boundingRect(canvas)));
    const int ink = cv::countNonZero(mask);
    const int holes = holesIn(mask);
    return {std::move(mask), ink, holes};
}

const auto& templates() {
    // Generate font variants once with the fonts already available in OpenCV.
    static const auto result = [] {
        std::array<std::vector<GlyphTemplate>, kAlphabet.size()> glyphs;
        for (size_t i = 0; i < kAlphabet.size(); ++i) {
            const std::string text(1, kAlphabet[i]);
            for (const int font : {cv::FONT_HERSHEY_SIMPLEX, cv::FONT_HERSHEY_DUPLEX,
                                   cv::FONT_HERSHEY_TRIPLEX}) {
                for (const int thickness : {3, 6}) {
                    cv::Mat canvas = cv::Mat::zeros(120, 120, CV_8UC1);
                    cv::putText(canvas, text, {12, 92}, font, 3.0, cv::Scalar(255), thickness);
                    glyphs[i].push_back(makeTemplate(canvas));
                }
            }
            if (kAlphabet[i] == '1') {
                cv::Mat canvas = cv::Mat::zeros(120, 120, CV_8UC1);
                // Painted digits also use a '1' with a diagonal flag and no foot.
                const std::vector<cv::Point> shape{
                    {28, 40}, {50, 22}, {65, 22}, {65, 98}, {50, 98}, {50, 43}, {28, 54}
                };
                cv::fillPoly(canvas, std::vector<std::vector<cv::Point>>{shape}, cv::Scalar(255));
                glyphs[i].push_back(makeTemplate(canvas));
            }
        }
        return glyphs;
    }();
    return result;
}

struct Match {
    char value = '\0';
    double score = 0.0;
};

Match matchGlyph(const cv::Mat& mask, bool letter) {
    const auto glyph = normalizeGlyph(mask);
    const int ink = cv::countNonZero(glyph);
    const int holes = holesIn(glyph);
    const auto& glyphs = templates();
    const size_t first = letter ? 0 : 26;
    const size_t end = letter ? 26 : kAlphabet.size();
    Match best;
    double second = 0.0;
    cv::Mat overlap;
    for (size_t i = first; i < end; ++i) {
        double score = 0.0;
        for (const auto& candidate : glyphs[i]) {
            cv::bitwise_and(glyph, candidate.mask, overlap);
            const double similarity = 2.0 * cv::countNonZero(overlap) / (ink + candidate.ink);
            score = std::max(score, similarity - 0.08 * std::abs(holes - candidate.holes));
        }
        if (score > best.score) {
            second = best.score;
            best = {kAlphabet[i], score};
        } else {
            second = std::max(second, score);
        }
    }
    return best.score >= 0.61 && best.score - second >= 0.018 ? best : Match{};
}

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
    Match letter;
    Match digit;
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
        components.push_back({box, matchGlyph(glyph, true), matchGlyph(glyph, false)});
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
