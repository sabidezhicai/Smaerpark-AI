# Application：应用单例（编排层）。
# Application 负责编排各功能模块。
# 依赖方向在这里一目了然：上层应用依赖下层模块，下层模块互不知道对方。
add_library(application STATIC Application.cpp)
target_link_libraries(application PUBLIC gui geometry detection occupancy core PRIVATE color ocr storage)
