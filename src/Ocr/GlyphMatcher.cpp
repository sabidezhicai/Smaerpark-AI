#include "Ocr/GlyphMatcher.h"

#include <opencv2/geometry/2d.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psd::ocr {
namespace {

constexpr int kGlyphWidth = 24;
constexpr int kGlyphHeight = 36;
constexpr std::string_view kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

cv::Mat normalizeGlyph(const cv::Mat& mask) {
    cv::Mat normalized;
    cv::resize(mask, normalized, {kGlyphWidth, kGlyphHeight}, 0, 0, cv::INTER_AREA);
    cv::threshold(normalized, normalized, 127, 255, cv::THRESH_BINARY);
    return normalized;
}

struct Holes {
    int count = 0;
    double centerY = 0.0;
};

Holes holesIn(const cv::Mat& mask) {
    std::vector<std::vector<cv::Point>> contours;
    std::vector<cv::Vec4i> hierarchy;
    cv::findContours(mask, contours, hierarchy, cv::RETR_CCOMP, cv::CHAIN_APPROX_SIMPLE);
    Holes holes;
    for (size_t i = 0; i < contours.size(); ++i) {
        if (hierarchy[i][3] >= 0 && cv::contourArea(contours[i]) >= 16) {
            const auto box = cv::boundingRect(contours[i]);
            holes.centerY = (box.y + box.height * 0.5) / mask.rows;
            ++holes.count;
        }
    }
    return holes;
}

struct GlyphTemplate {
    cv::Mat mask;
    int ink;
    Holes holes;
};

GlyphTemplate makeTemplate(const cv::Mat& canvas) {
    auto mask = normalizeGlyph(canvas(cv::boundingRect(canvas)));
    const int ink = cv::countNonZero(mask);
    const auto holes = holesIn(mask);
    return {std::move(mask), ink, holes};
}

cv::Mat roundedLoop(bool withTail) {
    cv::Mat canvas = cv::Mat::zeros(128, 84, CV_8UC1);
    const auto capsule = [&](int x, int top, int bottom, cv::Size radius, cv::Scalar color) {
        cv::rectangle(canvas, {x - radius.width, top}, {x + radius.width, bottom}, color, cv::FILLED);
        cv::ellipse(canvas, {x, top}, radius, 0, 0, 360, color, cv::FILLED);
        cv::ellipse(canvas, {x, bottom}, radius, 0, 0, 360, color, cv::FILLED);
    };
    capsule(38, 30, 84, {34, 28}, cv::Scalar(255));
    capsule(38, 33, 80, {17, 13}, cv::Scalar(0));
    if (withTail) cv::line(canvas, {47, 80}, {68, 111}, cv::Scalar(255), 14);
    return canvas;
}

cv::Mat roundedThree() {
    cv::Mat canvas = cv::Mat::zeros(112, 84, CV_8UC1);
    const std::vector<cv::Point> outline{
        {8, 34}, {8, 20}, {16, 10}, {29, 4}, {45, 2}, {61, 5}, {72, 13}, {78, 24},
        {77, 33}, {71, 43}, {61, 50}, {71, 56}, {78, 66}, {81, 80}, {78, 91},
        {68, 101}, {55, 107}, {37, 109}, {20, 105}, {9, 97}, {3, 86}, {3, 76},
        {20, 76}, {22, 86}, {32, 92}, {46, 95}, {57, 91}, {63, 85}, {63, 75},
        {58, 66}, {48, 62}, {31, 61}, {31, 47}, {45, 46}, {56, 42}, {61, 35},
        {61, 26}, {56, 20}, {45, 16}, {34, 17}, {25, 21}, {23, 29}, {23, 34}
    };
    cv::fillPoly(canvas, std::vector<std::vector<cv::Point>>{outline}, cv::Scalar(255));
    return canvas;
}

cv::Mat roundedSix() {
    // A rounded sans-serif digit complements the more angular Hershey variants.
    cv::Mat canvas = cv::Mat::zeros(108, 66, CV_8UC1);
    const std::vector<cv::Point> outline{
        {31, 6}, {44, 7}, {56, 15}, {63, 29}, {51, 34}, {44, 23}, {32, 20},
        {21, 26}, {16, 42}, {16, 52}, {25, 44}, {41, 44}, {54, 50}, {62, 63},
        {64, 77}, {59, 90}, {48, 99}, {35, 103}, {20, 101}, {10, 93}, {4, 80},
        {2, 62}, {3, 44}, {8, 27}, {17, 14}
    };
    cv::fillPoly(canvas, std::vector<std::vector<cv::Point>>{outline}, cv::Scalar(255));
    cv::ellipse(canvas, {33, 73}, {15, 17}, 0, 0, 360, cv::Scalar(0), cv::FILLED);
    return canvas;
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
                    auto glyph = makeTemplate(canvas);
                    if (kAlphabet[i] != '8' || glyph.holes.count == 2) {
                        glyphs[i].push_back(std::move(glyph));
                    }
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
            if (kAlphabet[i] == '6' || kAlphabet[i] == '9') {
                auto canvas = roundedSix();
                if (kAlphabet[i] == '9') cv::flip(canvas, canvas, -1);
                glyphs[i].push_back(makeTemplate(canvas));
            }
            if (kAlphabet[i] == '0' || kAlphabet[i] == 'Q') {
                glyphs[i].push_back(makeTemplate(roundedLoop(kAlphabet[i] == 'Q')));
            }
            if (kAlphabet[i] == '3') {
                glyphs[i].push_back(makeTemplate(roundedThree()));
            }
        }
        return glyphs;
    }();
    return result;
}

}  // namespace

GlyphMatch matchGlyph(const cv::Mat& mask, GlyphKind kind) {
    const auto glyph = normalizeGlyph(mask);
    const int ink = cv::countNonZero(glyph);
    const auto holes = holesIn(glyph);
    const auto& glyphs = templates();
    const bool letter = kind == GlyphKind::Letter;
    const bool narrowDigit = !letter && mask.cols < 0.38 * mask.rows;
    const size_t first = letter ? 0 : 26;
    const size_t end = letter ? 26 : kAlphabet.size();
    GlyphMatch best;
    double second = 0.0;
    cv::Mat overlap;
    for (size_t i = first; i < end; ++i) {
        double score = 0.0;
        for (const auto& candidate : glyphs[i]) {
            cv::bitwise_and(glyph, candidate.mask, overlap);
            const double similarity = 2.0 * cv::countNonZero(overlap) / (ink + candidate.ink);
            // The vertical position of a single hole separates shapes like 6 and 9.
            const double holeOffset = holes.count == 1 && candidate.holes.count == 1
                ? std::abs(holes.centerY - candidate.holes.centerY) : 0.0;
            const double penalty = 0.10 * std::abs(holes.count - candidate.holes.count) +
                                   0.23 * holeOffset;
            score = std::max(score, similarity - penalty);
        }
        if (narrowDigit && kAlphabet[i] != '1') score -= 0.13;
        if (score > best.score) {
            second = best.score;
            best = {kAlphabet[i], score};
        } else {
            second = std::max(second, score);
        }
    }
    const double margin = std::max(0.012, 0.07 * (1.0 - best.score));
    return best.score >= 0.61 && best.score - second >= margin ? best : GlyphMatch{};
}

}  // namespace psd::ocr
