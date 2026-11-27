add_library(color STATIC CarColorClassifier.cpp)
target_link_libraries(color PUBLIC core PRIVATE opencv_imgproc)
