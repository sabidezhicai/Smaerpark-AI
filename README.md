# Smaerpark AI

[简体中文](README_ZH.md)

Smaerpark AI is a student group project that uses C++ to analyze local parking lot photos and determine whether campus parking spaces are occupied.

## System Requirements

- Windows x64.
- Building from source requires the Visual Studio 2026 MSVC toolchain and the Windows SDK. The project uses C++17.
- The build has been verified with CMake 4.3.0.

## Libraries

- Place OpenCV 5.1.0 x64 in `third_party/opencv/` under the project root. The project uses the `core`, `imgproc`, `imgcodecs`, `dnn`, and `geometry` modules.
- The interface uses Qt Widgets and Qt Concurrent. The verified SDK is Qt 6.8.3 MSVC 2022 x64. Place it in `third_party/qt/6.8.3/msvc2022_64/` or set `Qt6_DIR` in CMake to the SDK's `lib/cmake/Qt6/` directory. The build copies the required Qt and OpenCV runtime files alongside the executable.

## Model

Vehicle detection uses a pretrained **YOLOv8n** model in FP32 ONNX format, loaded through OpenCV DNN. Place it at `models/yolov8n-det-fp32.onnx` under the project root.
