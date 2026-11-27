#include "Geometry/QuadDetector.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace psd {
namespace {

// For side edges the input is y and the output is x. For cross edges it is the reverse.
struct Line {
    float slope;
    float intercept;

    float at(float input) const { return slope * input + intercept; }
};

cv::Point2f intersect(const Line& side, const Line& cross) {
    const float y = (cross.slope * side.intercept + cross.intercept) /
                    (1.f - cross.slope * side.slope);
    return {side.at(y), y};
}

float brightnessCutoff(const cv::Mat& region) {
    std::array<int, 256> histogram{};
    for (int y = 0; y < region.rows; ++y) {
        const auto* row = region.ptr<uchar>(y);
        for (int x = 0; x < region.cols; ++x) ++histogram[row[x]];
    }
    const int medianRank = cvRound(region.total() * 0.50);
    const int brightRank = cvRound(region.total() * 0.985);
    int sum = 0;
    int median = 0;
    for (int brightness = 0; brightness < static_cast<int>(histogram.size()); ++brightness) {
        sum += histogram[brightness];
        if (sum < medianRank) median = brightness + 1;
        if (sum >= brightRank) {
            return median + std::max(8.f, 0.60f * (brightness - median));
        }
    }
    return 255.f;
}

cv::Mat paintMask(const cv::Mat& image, const cv::Mat& gray, double& threshold) {
    // Estimate pavement and paint brightness in overlapping columns. Interpolation
    // avoids making a shadowed side use the same cutoff as the sunlit side.
    constexpr int bands = 8;
    cv::Mat cutoffs(1, bands, CV_32F);
    const int startY = cvRound(gray.rows * 0.58f);
    for (int band = 0; band < bands; ++band) {
        const int startX = std::max(0, cvRound((band - 0.5f) * gray.cols / bands));
        const int endX = std::min(gray.cols, cvRound((band + 1.5f) * gray.cols / bands));
        cutoffs.at<float>(0, band) = brightnessCutoff(
            gray(cv::Rect(startX, startY, endX - startX, gray.rows - startY)));
    }
    cv::Mat interpolated, cutoffRow;
    cv::resize(cutoffs, interpolated, {gray.cols, 1}, 0, 0, cv::INTER_LINEAR);
    threshold = interpolated.at<float>(0, gray.cols / 2);
    interpolated.convertTo(cutoffRow, CV_8U);

    cv::Mat mask, hsv, saturation, neutral;
    cv::compare(gray, cv::repeat(cutoffRow, gray.rows, 1), mask, cv::CMP_GT);
    cv::cvtColor(image, hsv, cv::COLOR_BGR2HSV);
    cv::extractChannel(hsv, saturation, 1);
    cv::threshold(saturation, neutral, 82, 255, cv::THRESH_BINARY_INV);
    cv::bitwise_and(mask, neutral, mask);
    return mask;
}

float paintCoverage(const cv::Mat& mask, cv::Point2f from, cv::Point2f to) {
    constexpr int samples = 48;
    int hit = 0;
    for (int i = 0; i < samples; ++i) {
        const auto point = from + (to - from) * ((i + 0.5f) / samples);
        const int x = cvRound(point.x);
        const int y = cvRound(point.y);
        if (x >= 0 && x < mask.cols && y >= 0 && y < mask.rows && mask.at<uchar>(y, x)) {
            ++hit;
        }
    }
    return static_cast<float>(hit) / samples;
}

struct PaintEdges {
    std::optional<Line> near;
    std::vector<Line> left;
    std::vector<Line> right;
};

PaintEdges findPaintEdges(const cv::Mat& mask, const cv::Mat& support) {
    const float width = static_cast<float>(mask.cols);
    const float height = static_cast<float>(mask.rows);
    const int start = cvRound(height * 0.46f);
    std::vector<cv::Vec4i> segments;
    cv::HoughLinesP(mask.rowRange(start, mask.rows), segments, 1, CV_PI / 180.0,
                    std::max(12, cvRound(height * 0.055f)), height * 0.15f, height * 0.045f);

    PaintEdges edges;
    float bestNear = 0.f;
    for (const auto& segment : segments) {
        const float x = static_cast<float>(segment[0]);
        const float y = static_cast<float>(segment[1] + start);
        const float dx = static_cast<float>(segment[2] - segment[0]);
        const float dy = static_cast<float>(segment[3] - segment[1]);
        if (std::abs(dx) >= width * 0.27f && std::abs(dy) <= std::abs(dx) * 0.24f) {
            const Line line{dy / dx, y - (dy / dx) * x};
            const float midY = line.at(width * 0.5f);
            if (midY < height * 0.65f || midY >= height * 0.975f) continue;
            const float x1 = width * 0.22f;
            const float x2 = width * 0.78f;
            const float coverage = paintCoverage(support, {x1, line.at(x1)}, {x2, line.at(x2)});
            const float score = coverage + 0.25f * std::abs(dx) / width +
                                0.30f * midY / height;
            if (coverage >= 0.52f && score > bestNear) {
                edges.near = line;
                bestNear = score;
            }
        } else if (std::abs(dy) >= height * 0.12f) {
            const float slope = dx / dy;
            const float normalized = slope * height / width;
            if (std::abs(normalized) < 0.06f || std::abs(normalized) > 1.12f) continue;
            auto& side = slope < 0.f ? edges.left : edges.right;
            side.push_back({slope, x - slope * y});
        }
    }
    return edges;
}

struct CurbPeak {
    int y;
    float contrast;
};

std::vector<CurbPeak> curbPeaks(const cv::Mat& gray, int left, int right, float nearY) {
    cv::Mat profile;
    cv::reduce(gray.colRange(left, right), profile, 1, cv::REDUCE_AVG, CV_32F);
    const int radius = std::max(5, cvRound(gray.rows * 0.038f));
    const int blur = std::max(3, cvRound(gray.rows * 0.006f)) | 1;
    cv::blur(profile, profile, {1, blur});
    const float* rows = profile.ptr<float>();
    std::vector<CurbPeak> peaks;
    const int first = std::max(radius, cvRound(nearY - gray.rows * 0.56f));
    const int last = std::min(gray.rows - radius, cvRound(nearY - gray.rows * 0.21f));
    for (int y = first; y < last; ++y) {
        if (rows[y] < rows[y - 1] || rows[y] <= rows[y + 1]) continue;
        const float before = *std::min_element(rows + y - radius, rows + y - 1);
        const float after = *std::min_element(rows + y + 2, rows + y + radius + 1);
        const float rise = rows[y] - std::max(before, after);
        const float relative = rise / std::max(rows[y], 24.f);
        if (rise >= 3.f && relative >= 0.065f) peaks.push_back({y, relative});
    }
    return peaks;
}

struct CurbCandidate {
    Line line;
    float score;
};

std::vector<CurbCandidate> findCurbs(const cv::Mat& gray, const Line& near) {
    // Compensate for camera roll before averaging each side band. A slanted ridge
    // otherwise spreads its brightness across several rows and can disappear.
    const float center = (gray.cols - 1.f) / 2.f;
    cv::Mat aligned;
    if (std::abs(near.slope) * gray.cols >= 1.f) {
        const cv::Matx23f transform(1.f, 0.f, 0.f, -near.slope, 1.f, near.slope * center);
        cv::warpAffine(gray, aligned, transform, gray.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
    } else {
        aligned = gray;
    }
    const int outer = cvRound(gray.cols * 0.02f);
    const int inner = cvRound(gray.cols * 0.18f);
    const float lx = (outer + inner - 1) / 2.f;
    const float rx = gray.cols - 1.f - lx;
    const float nearY = near.at(center);
    const auto left = curbPeaks(aligned, outer, inner, nearY);
    const auto right = curbPeaks(aligned, gray.cols - inner, gray.cols - outer, nearY);
    std::vector<CurbCandidate> candidates;
    for (const auto& l : left) {
        for (const auto& r : right) {
            const float rise = static_cast<float>(r.y - l.y);
            const float disagreement = std::abs(rise) / gray.rows;
            if (disagreement > 0.095f) continue;

            const float heightOffset = std::abs((l.y + r.y) / (2.f * gray.rows) - 0.5f);
            const float score = std::sqrt(l.contrast * r.contrast) - 2.2f * disagreement -
                                1.35f * heightOffset;
            if (score > 0.f) {
                const float slope = near.slope + rise / (rx - lx);
                const float leftY = l.y + near.slope * (lx - center);
                candidates.push_back({{slope, leftY - slope * lx}, score});
            }
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
        return a.score > b.score;
    });
    std::vector<CurbCandidate> curbs;
    for (const auto& candidate : candidates) {
        const auto close = [&](const auto& other) {
            return std::abs(candidate.line.at(lx) - other.line.at(lx)) < gray.rows * 0.022f &&
                   std::abs(candidate.line.at(rx) - other.line.at(rx)) < gray.rows * 0.022f;
        };
        if (std::none_of(curbs.begin(), curbs.end(), close)) curbs.push_back(candidate);
        if (curbs.size() == 6) break;
    }
    return curbs;
}

struct SupportedSide {
    Line line;
    cv::Point2f far;
    cv::Point2f near;
    float coverage;
    float beyondCurb;
};

std::vector<SupportedSide> supportedSides(const std::vector<Line>& lines, const Line& near,
                                          const Line& curb, const cv::Mat& support, bool left) {
    const float width = static_cast<float>(support.cols);
    const float height = static_cast<float>(support.rows);
    std::vector<SupportedSide> sides;
    for (const auto& line : lines) {
        const auto top = intersect(line, curb);
        const auto bottom = intersect(line, near);
        if (top.x < 0.f || top.x >= width || bottom.x < 0.f || bottom.x >= width ||
            top.y < 0.f || bottom.y >= height || bottom.y - top.y < height * 0.18f) continue;
        const float midpoint = width * 0.5f;
        if (left ? top.x >= midpoint || bottom.x >= midpoint
                 : top.x <= midpoint || bottom.x <= midpoint) continue;

        // Require the visible lower section. The upper section can be occluded, but
        // when visible it helps distinguish the actual curb from a ridge behind it.
        const auto split = top + (bottom - top) * 0.24f;
        const float lowerCoverage = paintCoverage(support, split, bottom);
        if (lowerCoverage >= 0.52f) {
            const float upperCoverage = paintCoverage(support, top, split);
            const auto beyond = top - (bottom - top) * 0.14f;
            const float beyondCurb = paintCoverage(support, beyond, top);
            sides.push_back({line, top, bottom, 0.72f * lowerCoverage + 0.28f * upperCoverage,
                             beyondCurb});
        }
    }
    return sides;
}

}  // namespace

std::optional<Quad> QuadDetector::detect(const cv::Mat& bgr, QuadDebug* debug) const {
    if (debug) *debug = {};
    if (bgr.type() != CV_8UC3 || std::min(bgr.cols, bgr.rows) < 64) return std::nullopt;

    cv::Mat image;
    const int longSide = std::max(bgr.cols, bgr.rows);
    const double scale = static_cast<double>(std::clamp(longSide, 480, 1000)) / longSide;
    if (scale != 1.0) {
        cv::resize(bgr, image, {}, scale, scale, scale < 1.0 ? cv::INTER_AREA : cv::INTER_LINEAR);
    } else {
        image = bgr;
    }
    const float width = static_cast<float>(image.cols);
    const float height = static_cast<float>(image.rows);
    if (std::min(width, height) < 64.f) return std::nullopt;

    cv::Mat gray;
    cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    double threshold;
    const cv::Mat mask = paintMask(image, gray, threshold);
    cv::Mat support;
    const int radius = std::max(1, cvRound(height * 0.004f));
    cv::dilate(mask, support, cv::getStructuringElement(cv::MORPH_ELLIPSE,
                                                       {2 * radius + 1, 2 * radius + 1}));

    const auto paint = findPaintEdges(mask, support);
    if (!paint.near) return std::nullopt;
    const auto curbs = findCurbs(gray, *paint.near);

    struct SlotEdges {
        SupportedSide left;
        SupportedSide right;
        Line curb;
    };
    std::optional<SlotEdges> best;
    float bestScore = 0.f;
    for (const auto& curb : curbs) {
        const auto left = supportedSides(paint.left, *paint.near, curb.line, support, true);
        const auto right = supportedSides(paint.right, *paint.near, curb.line, support, false);
        for (const auto& l : left) {
            for (const auto& r : right) {
                const float nearWidth = (r.near.x - l.near.x) / width;
                const float farWidth = (r.far.x - l.far.x) / width;
                if (nearWidth < 0.28f || farWidth < 0.12f || nearWidth - farWidth < 0.04f) continue;

                // Photos are framed around the target. Favor supported pairs enclosing the
                // center without including a neighboring bay in the same quadrilateral.
                const float nearOffset = std::abs((l.near.x + r.near.x) / width - 1.f) / 2.f;
                const float farOffset = std::abs((l.far.x + r.far.x) / width - 1.f) / 2.f;
                const float asymmetry = std::abs(l.line.slope + r.line.slope) * height / width;
                const float score = std::min(l.coverage, r.coverage) +
                                    0.35f * (l.coverage + r.coverage) + 1.75f * curb.score -
                                    0.32f * std::min(l.beyondCurb, r.beyondCurb) -
                                    2.8f * nearOffset - 1.5f * farOffset -
                                    0.32f * nearWidth - 0.35f * asymmetry;
                if (score > bestScore) {
                    best = SlotEdges{l, r, curb.line};
                    bestScore = score;
                }
            }
        }
    }
    if (!best) return std::nullopt;

    const auto normalize = [width, height](cv::Point2f p) {
        return cv::Point2f(p.x / width, p.y / height);
    };
    if (debug) {
        debug->threshold = threshold;
        debug->leftA = best->left.line.slope;
        debug->leftB = best->left.line.intercept / scale;
        debug->rightA = best->right.line.slope;
        debug->rightB = best->right.line.intercept / scale;
        debug->nearY = cvRound(paint.near->at(width * 0.5f) / height * bgr.rows);
        debug->farY = cvRound(best->curb.at(width * 0.5f) / height * bgr.rows);
        debug->farFromCurb = true;
    }
    return Quad{normalize(best->left.far), normalize(best->right.far),
                normalize(best->right.near), normalize(best->left.near)};
}

}  // namespace psd
