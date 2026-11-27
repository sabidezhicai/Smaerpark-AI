#pragma once

#include "Core/Types.h"

#include <opencv2/core.hpp>

#include <optional>
#include <string>

namespace psd {

class SlotIdReader {
public:
    std::optional<std::string> read(const cv::Mat& image, const Quad& quad) const;
};

}  // namespace psd
