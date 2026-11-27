# 验证工具（非产品功能）
# model_probe   ：验证模型能否加载/推理 + 画框（复用 detection 模块，不重复实现推理）
# geometry_probe：批量跑四边形检测，输出叠加图与坐标（复用 geometry 模块）

add_executable(model_probe model_probe.cpp)
target_link_libraries(model_probe PRIVATE detection opencv_imgcodecs opencv_imgproc)
copy_runtime_dlls(model_probe)

add_executable(geometry_probe geometry_probe.cpp)
target_link_libraries(geometry_probe PRIVATE geometry opencv_imgcodecs opencv_imgproc)
copy_runtime_dlls(geometry_probe)
