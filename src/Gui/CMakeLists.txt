add_library(gui STATIC Gui.cpp ImagePicker.cpp ParkingWindow.cpp)
target_link_libraries(gui
    PUBLIC project_options opencv_core
    PRIVATE application opencv_highgui opencv_imgcodecs opencv_imgproc comdlg32)
