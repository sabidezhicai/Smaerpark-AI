add_subdirectory(Core)
add_subdirectory(Geometry)
add_subdirectory(Detection)
add_subdirectory(Occupancy)
add_subdirectory(Color)
add_subdirectory(Ocr)
add_subdirectory(Storage)
add_subdirectory(Application)
add_subdirectory(Gui)

add_executable(parking_detect main.cpp)
target_link_libraries(parking_detect PRIVATE application gui)

# 将运行所需的 OpenCV DLL 放到可执行文件旁。
file(GLOB OPENCV_DLLS "${OpenCV_DIR}/../bin/*.dll")
add_custom_command(TARGET parking_detect POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${OPENCV_DLLS} $<TARGET_FILE_DIR:parking_detect>
    COMMENT "复制 OpenCV DLL 到 parking_detect 输出目录"
    VERBATIM)
