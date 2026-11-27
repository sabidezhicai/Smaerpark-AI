# Core：纯数据结构（只有头文件），所以是 INTERFACE 库。
# 依赖：只需要公共使用要求（OpenCV 头文件路径）。
add_library(core INTERFACE)
target_link_libraries(core INTERFACE project_options)
