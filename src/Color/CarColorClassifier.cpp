#include "Color/CarColorClassifier.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace psd {
namespace {

using BrightnessHistogram = std::array<int, 256>;
constexpr int kNeutralSaturation = 55;

int percentile(const BrightnessHistogram& histogram, int count, double fraction) {
    const int rank = std::max(1, cvCeil(count * fraction));
    int seen = 0;
    for (int brightness = 0; brightness < static_cast<int>(histogram.size()); ++brightness) {
        seen += histogram[brightness];
        if (seen >= rank) return brightness;
    }
    return 0;
}

struct Sample {
    cv::Scalar sum{};
    int count = 0;

    void add(const cv::Vec3b& bgr) {
        sum += cv::Scalar(bgr[0], bgr[1], bgr[2]);
        ++count;
    }

    cv::Scalar mean() const { return sum * (1.0 / count); }
};

CarColor hueColor(int hue, int value) {
    if (hue < 9 || hue >= 170) return CarColor::Red;
    if (hue < 24 && value < 160) return CarColor::Brown;
    if (hue >= 20 && hue < 38) return CarColor::Yellow;
    if (hue >= 38 && hue < 86) return CarColor::Green;
    if (hue >= 86 && hue < 135) return CarColor::Blue;
    return CarColor::Other;
}

// Use the neutral foreground (including the slot markings) as an exposure reference.
// A flat or uninformative background leaves the default white level in place.
int whiteLevel(const cv::Mat& image, const cv::Rect2f& vehicle) {
    constexpr int defaultWhite = 230;
    const int step = std::max(1, std::min(image.cols, image.rows) / 100);
    const int firstRow = std::clamp(cvRound(vehicle.y + vehicle.height * 0.5f), 0, image.rows);
    BrightnessHistogram histogram{};
    int count = 0;
    for (int y = firstRow; y < image.rows; y += step) {
        const auto* row = image.ptr<cv::Vec3b>(y);
        for (int x = 0; x < image.cols; x += step) {
            if (y < vehicle.y + vehicle.height && x >= vehicle.x && x < vehicle.x + vehicle.width) {
                continue;
            }
            const auto& pixel = row[x];
            const int value = std::max({pixel[0], pixel[1], pixel[2]});
            const int minimum = std::min({pixel[0], pixel[1], pixel[2]});
            if ((value - minimum) * 255 <= 38 * value) {
                ++histogram[value];
                ++count;
            }
        }
    }
    if (count < 40) return defaultWhite;
    const int high = percentile(histogram, count, 0.95);
    const int middle = percentile(histogram, count, 0.5);
    return high >= 120 && high - middle >= 40 ? high : defaultWhite;
}

CarColor neutralColor(double brightness) {
    if (brightness < 0.27) return CarColor::Black;
    if (brightness < 0.56) return CarColor::Gray;
    if (brightness < 0.83) return CarColor::Silver;
    return CarColor::White;
}

}  // namespace

CarColorClassifier::Result CarColorClassifier::classify(const cv::Mat& image,
                                                        const cv::Rect2f& vehicle) const {
    if (image.empty() || image.type() != CV_8UC3 || vehicle.empty()) return {};

    // In the current front-facing captures, the middle strip samples the hood,
    // above the grille and below most of the windshield.
    const cv::Rect2f hood(vehicle.x + vehicle.width * 0.18f, vehicle.y + vehicle.height * 0.34f,
                         vehicle.width * 0.64f, vehicle.height * 0.16f);
    const cv::Rect bounds(0, 0, image.cols, image.rows);
    const cv::Rect region = static_cast<cv::Rect>(hood) & bounds;
    if (region.width < 4 || region.height < 4) return {};

    cv::Mat body, hsv;
    cv::resize(image(region), body, {std::min(region.width, 96), std::min(region.height, 48)},
               0, 0, cv::INTER_AREA);
    cv::cvtColor(body, hsv, cv::COLOR_BGR2HSV);

    std::array<Sample, static_cast<size_t>(CarColor::Other) + 1> colored{};
    BrightnessHistogram neutral{};
    int neutralCount = 0;
    for (int y = 0; y < hsv.rows; ++y) {
        for (int x = 0; x < hsv.cols; ++x) {
            const auto& pixel = hsv.at<cv::Vec3b>(y, x);
            const int value = pixel[2];
            if (pixel[1] <= kNeutralSaturation || value < 35) {
                ++neutral[value];
                ++neutralCount;
            } else {
                const auto color = hueColor(pixel[0], value);
                colored[static_cast<size_t>(color)].add(body.at<cv::Vec3b>(y, x));
            }
        }
    }

    const auto best = std::max_element(colored.begin(), colored.end(),
                                      [](const auto& a, const auto& b) { return a.count < b.count; });
    const int pixels = body.rows * body.cols;
    if (best->count >= 0.45 * pixels && best->count >= neutralCount) {
        const auto color = static_cast<CarColor>(best - colored.begin());
        return {color, best->mean()};
    }
    if (neutralCount < 0.55 * pixels) return {};

    const int median = percentile(neutral, neutralCount, 0.5);
    Sample representative;
    for (int y = 0; y < hsv.rows; ++y) {
        for (int x = 0; x < hsv.cols; ++x) {
            const auto& pixel = hsv.at<cv::Vec3b>(y, x);
            if ((pixel[1] <= kNeutralSaturation || pixel[2] < 35) && std::abs(pixel[2] - median) <= 24) {
                representative.add(body.at<cv::Vec3b>(y, x));
            }
        }
    }
    return {neutralColor(static_cast<double>(median) / whiteLevel(image, vehicle)),
            representative.mean()};
}

}  // namespace psd
