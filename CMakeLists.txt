# 顶层：只做三件事——建工程、找依赖、按目录把各目标加进来。
# 每个目录有自己的 CMakeLists.txt 与一个目标，依赖用 target_link_libraries 传递。
#
# 用法：cmake --preset vs  →  cmake --build --preset release

cmake_minimum_required(VERSION 3.20)
project(SmaerparkAI LANGUAGES CXX)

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
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs dnn geometry)
message(STATUS "OpenCV ${OpenCV_VERSION}")

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Concurrent
    PATHS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/qt/6.8.3/msvc2022_64")

# ---------------------------------------------------------------- 公共编译设置
add_library(project_options INTERFACE)
target_include_directories(project_options INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(project_options INTERFACE
    /utf-8)                      # 源码是 UTF-8，否则中文乱码
target_compile_definitions(project_options INTERFACE
    NOMINMAX                     # 防止 <windows.h> 的 min/max 宏冲突（error C2589）
    WIN32_LEAN_AND_MEAN)

add_subdirectory(src)
