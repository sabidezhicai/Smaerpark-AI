# Smaerpark AI

Smaerpark AI 是一个学生小组项目，使用 C++ 分析本地停车场照片，判断校园车位的占用状态。

## 运行环境

- Windows x64。
- 从源码构建使用 Visual Studio 2026 的 MSVC 工具链和 Windows SDK，语言标准为 C++17。
- 已验证的 CMake 版本为 4.3.0。

## 依赖库

- OpenCV 5.1.0 x64 放在项目根目录的 `third_party/opencv/`。项目使用 `core`、`imgproc`、`imgcodecs`、`dnn` 和 `geometry`。
- 界面使用 Qt Widgets 和 Qt Concurrent。已验证的 SDK 是 Qt 6.8.3 MSVC 2022 x64，可放在 `third_party/qt/6.8.3/msvc2022_64/`，或在 CMake 中将 `Qt6_DIR` 指向 SDK 的 `lib/cmake/Qt6/`。构建时会将 Qt 和 OpenCV 的运行文件复制到可执行文件旁。

## 模型

车辆检测使用预训练的 **YOLOv8n** 模型，以 FP32 ONNX 格式通过 OpenCV DNN 加载。模型文件放在项目根目录的 `models/yolov8n-det-fp32.onnx`。
