# Geometry：车位四边形自动检测。
# 依赖：core（返回 Quad 等数据结构）。
add_library(geometry STATIC QuadDetector.cpp)
target_link_libraries(geometry PUBLIC core PRIVATE opencv_imgproc)
