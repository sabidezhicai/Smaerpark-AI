#include "Ocr/PlateReader.h"
#include "Ocr/GlyphMatcher.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace psd {
namespace {

constexpr int kSearchWidth = 400;
constexpr int kLetterCount = 3;
constexpr int kCharacterCount = 7;
constexpr double kMaxCharacterAspect = 0.92;
constexpr double kMaxWideLetterAspect = 1.10;

struct Character {
    cv::Rect box;
    ocr::GlyphMatch letter;
    ocr::GlyphMatch digit;
    double brightness;
};

cv::Mat plateSearch(const cv::Mat& image, const cv::Rect2f& vehicle) {
    // Front-facing samples put the plate in the lower center of the target vehicle.
    const cv::Rect2f search(vehicle.x + vehicle.width * 0.22f, vehicle.y + vehicle.height * 0.50f,
                           vehicle.width * 0.58f, vehicle.height * 0.40f);
    const cv::Rect region = static_cast<cv::Rect>(search) & cv::Rect(0, 0, image.cols, image.rows);
    if (region.width < 40 || region.height < 20) return {};

    cv::Mat gray, scaled;
    cv::cvtColor(image(region), gray, cv::COLOR_BGR2GRAY);
    const double scale = static_cast<double>(kSearchWidth) / gray.cols;
    cv::resize(gray, scaled, {}, scale, scale, scale < 1.0 ? cv::INTER_AREA : cv::INTER_LINEAR);
    return scaled;
}

std::vector<Character> findCharacters(const cv::Mat& gray) {
    cv::Mat blurred, contrast, mask;
    cv::GaussianBlur(gray, blurred, {3, 3}, 0.0);
    cv::morphologyEx(blurred, contrast, cv::MORPH_TOPHAT,
                     cv::getStructuringElement(cv::MORPH_RECT, {17, 17}));
    const double threshold = cv::threshold(contrast, mask, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
    if (threshold < 15.0) cv::threshold(contrast, mask, 15.0, 255, cv::THRESH_BINARY);

    cv::Mat labels, stats, centroids;
    const int count = cv::connectedComponentsWithStats(mask, labels, stats, centroids);
    std::vector<Character> result;
    for (int i = 1; i < count; ++i) {
        const int* data = stats.ptr<int>(i);
        const cv::Rect box(data[cv::CC_STAT_LEFT], data[cv::CC_STAT_TOP],
                           data[cv::CC_STAT_WIDTH], data[cv::CC_STAT_HEIGHT]);
        if (box.height < 17 || box.height > 52 || box.width < 3 || box.width > kMaxWideLetterAspect * box.height ||
            data[cv::CC_STAT_AREA] < 0.22 * box.area()) {
            continue;
        }
        cv::Mat glyph;
        cv::compare(labels(box), i, glyph, cv::CMP_EQ);
        const auto letter = ocr::matchGlyph(glyph, ocr::GlyphKind::Letter);
        const bool wide = box.width > kMaxCharacterAspect * box.height;
        if (wide && letter.value != 'M' && letter.value != 'W') continue;

        const auto digit = wide ? ocr::GlyphMatch{} : ocr::matchGlyph(glyph, ocr::GlyphKind::Digit);
        result.push_back({box, letter, digit, cv::mean(gray(box), glyph)[0]});
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.box.x < b.box.x;
    });
    return result;
}

bool sameRow(const cv::Rect& first, const cv::Rect& other) {
    const int height = std::max(first.height, other.height);
    const double firstCenter = first.y + first.height * 0.5;
    const double otherCenter = other.y + other.height * 0.5;
    return std::min(first.height, other.height) >= 0.72 * height &&
           std::abs(firstCenter - otherCenter) <= 0.34 * height;
}

}  // namespace

std::optional<std::string> PlateReader::read(const cv::Mat& image,
                                            const cv::Rect2f& vehicle) const {
    if (image.empty() || image.type() != CV_8UC3 || vehicle.empty()) return std::nullopt;
    const auto gray = plateSearch(image, vehicle);
    if (gray.empty()) return std::nullopt;
    const auto characters = findCharacters(gray);

    double bestScore = 0.0;
    std::optional<std::string> best;
    for (const auto& anchor : characters) {
        std::vector<const Character*> row;
        for (const auto& character : characters) {
            if (sameRow(anchor.box, character.box)) row.push_back(&character);
        }
        for (size_t first = 0; first + kCharacterCount <= row.size(); ++first) {
            const int height = anchor.box.height;
            cv::Rect bounds;
            std::string number;
            double score = 0.0;
            double brightness = 0.0;
            int wordGap = 0;
            int widestGap = 0;
            for (int i = 0; i < kCharacterCount; ++i) {
                const auto& current = *row[first + i];
                const auto& match = i < kLetterCount ? current.letter : current.digit;
                if (match.value == '\0') break;
                if (i > 0) {
                    const int gap = current.box.x - row[first + i - 1]->box.br().x;
                    if (gap < -0.10 * height || gap > 0.90 * height) break;
                    if (i == kLetterCount) {
                        wordGap = gap;
                        number += ' ';
                    } else {
                        widestGap = std::max(widestGap, gap);
                    }
                }
                number += match.value;
                score += match.score;
                brightness += current.brightness;
                bounds |= current.box;
            }
            if (number.size() != kCharacterCount + 1 || wordGap < widestGap + 0.08 * height ||
                bounds.width < 3.2 * height || bounds.width > 6.8 * height ||
                brightness / kCharacterCount - cv::mean(gray(bounds))[0] < 30.0) {
                continue;
            }
            const double center = bounds.x + bounds.width * 0.5;
            score -= std::abs(center - gray.cols * 0.5) / gray.cols;
            if (score > bestScore) {
                bestScore = score;
                best = std::move(number);
            }
        }
    }
    return best;
}

}  // namespace psd
