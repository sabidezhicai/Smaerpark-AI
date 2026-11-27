#pragma once

#include <opencv2/core.hpp>

namespace psd::ocr {

enum class GlyphKind { Letter, Digit };

struct GlyphMatch {
    char value = '\0';
    double score = 0.0;
};

GlyphMatch matchGlyph(const cv::Mat& mask, GlyphKind kind);

}  // namespace psd::ocr
