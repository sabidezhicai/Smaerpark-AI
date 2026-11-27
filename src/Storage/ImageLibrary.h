#pragma once

#include <opencv2/core.hpp>

#include <filesystem>
#include <system_error>
#include <vector>

namespace psd {

std::vector<std::filesystem::path> listImageGroups(const std::filesystem::path& imageRoot,
                                                  std::error_code& error);
std::vector<std::filesystem::path> listGroupImages(const std::filesystem::path& group,
                                                  std::error_code& error);
cv::Mat readParkingImage(const std::filesystem::path& file);
std::filesystem::path importParkingImage(const std::filesystem::path& source,
                                         const std::filesystem::path& imageRoot,
                                         std::error_code& error);

}  // namespace psd
