# Detection：车辆检测（YOLOv8 ONNX）。
# 依赖：core（输出复用 Car 结构）。不认识 Gui / Application。
add_library(detection STATIC Detector.cpp)
target_link_libraries(detection PUBLIC core opencv_dnn PRIVATE opencv_imgproc)
