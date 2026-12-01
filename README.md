# Smaerpark AI

[简体中文](README_ZH.md)

Smaerpark AI is a student group project that uses C++ to analyze local parking lot photos and determine whether campus parking spaces are occupied.

## Quick start for Windows users

### How to use

Download `SmaerparkAI-Windows-x64.zip` from the Releases page.

> The portable package targets Windows 10 (version 1809 or later) and Windows 11 on x64.

1. In File Explorer, right-click the ZIP and choose **Extract All…**. Keep the executable and the other extracted files and folders together.
2. Open the extracted folder and double-click `SmaerparkAI.exe`.
3. Click **Import photos** and select one or more local JPG, JPEG, or PNG photos. The app processes them one at a time.
4. Check the parking overview for occupied, vacant, and unassessed spaces. Hover over a space to preview vehicle information, or click it to see the source photo and detection results.

> Imported photos and cached results are stored in `Image/` and `cache/`, respectively, inside the application folder.

## Developer setup

### Development and build

- Development and local testing used Windows 11 x64 (build 26300).
- The verified C++17 toolchain is Visual Studio 2026 with MSVC v145 and Windows SDK 10.0.26100.0. Use the **Desktop development with C++** workload. [Visual Studio 2026 downloads](https://visualstudio.microsoft.com/downloads/) · [Windows SDK downloads](https://learn.microsoft.com/en-us/windows/apps/windows-sdk/downloads)
- CMake 4.3.0 was used with the `vs` preset to build the `Debug` and `Release` configurations. [CMake 4.3.0 release](https://github.com/Kitware/CMake/releases/tag/v4.3.0)

### Runtime requirements

- The application targets Windows 10 (version 1809 or later) and Windows 11 on x64. [Qt 6.8 Windows platform requirements](https://doc.qt.io/qt-6.8/windows.html)
- The Release executable needs the x64 Microsoft Visual C++ runtime, the Qt and OpenCV runtime libraries, and the ONNX model described below. [Microsoft Visual C++ runtime downloads](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist#latest-supported-redistributable-version)

### Libraries

- Place OpenCV 5.1.0 x64 in `third_party/opencv/` under the project root. The project uses the `core`, `imgproc`, `imgcodecs`, `dnn`, and `geometry` modules. [OpenCV 5.1.0 release](https://github.com/opencv/opencv/releases/tag/5.1.0)
- The interface uses Qt Widgets and Qt Concurrent. The verified SDK is Qt 6.8.3 MSVC 2022 x64. Place it in `third_party/qt/6.8.3/msvc2022_64/` or set `Qt6_DIR` in CMake to the SDK's `lib/cmake/Qt6/` directory. The build copies the required Qt and OpenCV runtime files alongside the executable. [Qt online installer](https://www.qt.io/development/download-qt-installer-oss)

### Model

Vehicle detection uses a pretrained **YOLOv8n** model in FP32 ONNX format, loaded through OpenCV DNN. Place it at `models/yolov8n-det-fp32.onnx` under the project root.
