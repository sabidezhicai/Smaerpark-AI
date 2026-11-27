#pragma once

#include <opencv2/core.hpp>

#include <optional>
#include <string>

namespace psd {

class PlateReader {
public:
    std::optional<std::string> read(const cv::Mat& image, const cv::Rect2f& vehicle) const;
};

}  // namespace psd
