# Smaerpark AI

[简体中文](README_ZH.md)

Smaerpark AI is a student group project that uses C++ to analyze local parking lot photos and determine whether campus parking spaces are occupied.

## System Requirements

- Windows x64.
- Building from source requires the Visual Studio 2026 MSVC toolchain and the Windows SDK. The project uses C++17.
- The build has been verified with CMake 4.3.0.

## Libraries

- Place OpenCV 5.1.0 x64 in `third_party/opencv/` under the project root. The project uses the `core`, `imgproc`, `imgcodecs`, `highgui`, `dnn`, and `geometry` modules. The build copies the OpenCV DLLs alongside the executable.
- The Windows file picker uses `comdlg32` from the Windows SDK.

## Model

Vehicle detection uses a pretrained **YOLOv8n** model in FP32 ONNX format, loaded through OpenCV DNN. Place it at `models/yolov8n-det-fp32.onnx` under the project root.
