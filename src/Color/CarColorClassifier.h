#pragma once

#include "Core/Types.h"

#include <opencv2/core.hpp>

namespace psd {

class CarColorClassifier {
public:
    struct Result {
        CarColor color = CarColor::Unknown;
        cv::Scalar colorBgr{};
    };

    Result classify(const cv::Mat& image, const cv::Rect2f& vehicle) const;
};

}  // namespace psd
