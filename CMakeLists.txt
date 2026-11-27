# 顶层：只做三件事——建工程、找依赖、按目录把各目标加进来。
# 每个目录有自己的 CMakeLists.txt 与一个目标，依赖用 target_link_libraries 传递。
#
# 用法：cmake --preset vs  →  cmake --build --preset release

cmake_minimum_required(VERSION 3.20)
project(ParkingSlotDetector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 所有可执行文件 / 静态库统一输出到 build\<Config>\，不随子目录散落
# （多配置生成器会自动追加顶层配置名，即 build\Release、build\Debug）
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

# ---------------------------------------------------------------- 依赖
# 项目内 OpenCV（相对路径，不依赖系统安装）
set(OpenCV_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/opencv/build/x64/vc16/lib")
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs highgui dnn geometry)
message(STATUS "OpenCV ${OpenCV_VERSION}")

# ---------------------------------------------------------------- 公共使用要求
# 所有目标共用的"使用要求"集中在这里：头文件搜索路径、编译选项、宏定义、链接库。
# 任何目标只要 target_link_libraries(<target> PRIVATE project_options) 就自动继承。
add_library(project_options INTERFACE)
target_include_directories(project_options INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${OpenCV_INCLUDE_DIRS})
target_compile_options(project_options INTERFACE
    /utf-8)                      # 源码是 UTF-8，否则中文乱码
target_compile_definitions(project_options INTERFACE
    NOMINMAX                     # 防止 <windows.h> 的 min/max 宏冲突（error C2589）
    WIN32_LEAN_AND_MEAN)
target_link_libraries(project_options INTERFACE ${OpenCV_LIBS})

# ---------------------------------------------------------------- 运行期 DLL
# 把 OpenCV 的 DLL 复制到 exe 旁边，这样不用改系统 PATH 也能直接运行。
# 注：这里把 Release/Debug 两套 DLL 都复制（每个输出目录约 220 MB）。
# 曾尝试用 $<$<CONFIG:Debug>> 只复制对应配置，但 VS 生成器下
# COMMAND_EXPAND_LISTS 会把嵌套 genex 展开坏（出现 $<0:...>），
# 为可靠性保持简单写法；真要瘦身再改成独立的 cmake -P 脚本。
file(GLOB OPENCV_DLLS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/opencv/build/x64/vc16/bin/*.dll")

function(copy_runtime_dlls target)
    if(NOT WIN32)
        return()
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${OPENCV_DLLS} $<TARGET_FILE_DIR:${target}>
        COMMENT "复制 OpenCV DLL 到 ${target} 输出目录")
endfunction()

# ---------------------------------------------------------------- 各目录的目标
add_subdirectory(src/Core)          # core          （接口库，只有头文件）
add_subdirectory(src/Gui)           # gui           （GUI 绘制与鼠标命中）
add_subdirectory(src/Geometry)      # geometry      （车位四边形检测）
add_subdirectory(src/Detection)     # detection     （YOLOv8 车辆检测）
add_subdirectory(src/Occupancy)     # occupancy     （邻车过滤 + 占用判定）
add_subdirectory(src/Color)         # color         （目标车辆主色）
add_subdirectory(src/Ocr)           # ocr           （地面车位编号）
add_subdirectory(src/Storage)       # storage       （按组分析缓存）
add_subdirectory(src/Application)   # application   （应用单例，编排层）
add_subdirectory(src)               # parking_detect（可执行程序）
add_subdirectory(tools)             # model_probe / geometry_probe（验证工具）
