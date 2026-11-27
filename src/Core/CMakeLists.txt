# Core：纯数据结构（只有头文件），所以是 INTERFACE 库。
add_library(core INTERFACE)
target_link_libraries(core INTERFACE project_options opencv_core)
