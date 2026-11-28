add_library(gui STATIC ParkingGrid.cpp ParkingPhoto.cpp ParkingWindow.cpp)
target_link_libraries(gui
    PUBLIC core Qt6::Widgets
    PRIVATE application Qt6::Concurrent)
# 保留 ParkingLot::slots 等已有成员名。
target_compile_definitions(gui PUBLIC QT_NO_KEYWORDS)
