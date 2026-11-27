add_library(application STATIC Application.cpp)
target_link_libraries(application
    PUBLIC core detection
    PRIVATE geometry occupancy color ocr storage)
