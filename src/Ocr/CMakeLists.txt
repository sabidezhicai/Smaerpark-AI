add_library(ocr STATIC GlyphMatcher.cpp SlotIdReader.cpp PlateReader.cpp)
target_link_libraries(ocr PUBLIC core)
