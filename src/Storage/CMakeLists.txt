add_library(storage STATIC GroupCache.cpp ImageLibrary.cpp)
target_link_libraries(storage PUBLIC core PRIVATE opencv_imgcodecs)
