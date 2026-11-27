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

copy_runtime_dlls(parking_detect)
