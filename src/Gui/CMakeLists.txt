# Gui：窗口界面层（OpenCV HighGUI）。
# 依赖：project_options（OpenCV 的 include 与链接）。
# 注意：这里刻意不链接 core / geometry，因为 Gui 不应该认识业务类型。
add_library(gui STATIC Gui.cpp ImagePicker.cpp)
target_link_libraries(gui PUBLIC project_options)
target_link_libraries(gui PRIVATE comdlg32)
