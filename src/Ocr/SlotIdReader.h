#pragma once

#include "Core/Types.h"

namespace psd {

class SlotIdReader {
public:
    std::optional<std::string> read(const cv::Mat& image, const Quad& quad) const;
};

}  // namespace psd
