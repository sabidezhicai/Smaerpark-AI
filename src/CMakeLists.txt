# 可执行程序：只有 main.cpp，其余全部来自 application 目标。
add_executable(parking_detect main.cpp)
target_link_libraries(parking_detect PRIVATE application)

copy_runtime_dlls(parking_detect)
