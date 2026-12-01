# Smaerpark AI

Smaerpark AI 是一个学生小组项目，使用 C++ 分析本地停车场照片，判断校园车位的占用状态。

## 普通用户快速上手

### 使用步骤

从Releases获取 `SmaerparkAI-Windows-x64.zip`。

>支持平台： Windows 10（1809 或以上）和 Windows 11 的 x64 系统。

1. 在文件资源管理器中右键点击 ZIP，选择 **全部解压缩**。将可执行文件和其余解压出来的文件、文件夹保留在一起。
2. 打开解压后的文件夹，双击 `SmaerparkAI.exe`。
3. 点击 **Import photos**，选择一张或多张本地 JPG、JPEG 或 PNG 照片。程序会逐张处理。
4. 在车位总览中查看已占用、空闲和未判定状态。鼠标悬停在车位方格上可以预览车辆信息，点击方格可以查看原始照片和识别结果。

>照片以及缓存在 `软件根目录/Image`和 `软件根目录/cache`中

## 开发者环境

### 开发与构建

- 项目在 Windows 11 x64（内部版本 26300）上开发和测试。
- 项目使用 C++17。已验证的工具链为 Visual Studio 2026、MSVC v145 和 Windows SDK 10.0.26100.0。安装 Visual Studio 时选择 **使用 C++ 的桌面开发** 工作负载。 [Visual Studio 2026 下载](https://visualstudio.microsoft.com/downloads/) · [Windows SDK 下载](https://learn.microsoft.com/en-us/windows/apps/windows-sdk/downloads)
- 使用 CMake 4.3.0 和 `vs` 预设构建 `Debug`、`Release` 两种配置。 [CMake 4.3.0 发布页](https://github.com/Kitware/CMake/releases/tag/v4.3.0)

### 运行环境

- 程序面向 Windows 10（1809 或以上）和 Windows 11 的 x64 系统。  [Qt 6.8 的 Windows 平台要求](https://doc.qt.io/qt-6.8/windows.html)
- 运行 Release 程序需要 x64 版 Microsoft Visual C++ 运行库、Qt 与 OpenCV 运行库，以及下文所列的 ONNX 模型。 [Microsoft Visual C++ 运行库下载](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist#latest-supported-redistributable-version)

### 依赖库

- OpenCV 5.1.0 x64 放在项目根目录的 `third_party/opencv/`。项目使用 `core`、`imgproc`、`imgcodecs`、`dnn` 和 `geometry`。 [OpenCV 5.1.0 发布页](https://github.com/opencv/opencv/releases/tag/5.1.0)
- 界面使用 Qt Widgets 和 Qt Concurrent。已验证的 SDK 是 Qt 6.8.3 MSVC 2022 x64，可放在 `third_party/qt/6.8.3/msvc2022_64/`，或在 CMake 中将 `Qt6_DIR` 指向 SDK 的 `lib/cmake/Qt6/`。构建时会将 Qt 和 OpenCV 的运行文件复制到可执行文件旁。 [Qt 在线安装器](https://www.qt.io/development/download-qt-installer-oss)

### 模型

车辆检测使用预训练的 **YOLOv8n** 模型，以 FP32 ONNX 格式通过 OpenCV DNN 加载。模型文件放在项目根目录的 `models/yolov8n-det-fp32.onnx`。
