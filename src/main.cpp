// 进程入口：只驱动生命周期，不碰 OpenCV、不碰界面细节。
//
//   init()    —— 准备（加载模型、扫描图片、建窗口）
//   update()  —— 处理一帧，返回 false 表示该退出
//   destroy() —— 收尾（自检截图、关窗口）
//
// 这样"控制流"留在 main 里，一眼看清从启动到退出的顺序；
// 而"每帧具体做什么"留在 Application 里，main 不需要知道 imshow/waitKey。
#include "Application/Application.h"

int main(int argc, char** argv) {
    psd::Application& app = psd::Application::instance();

    if (!app.init(argc, argv)) {
        return 1;
    }
    while (app.update()) {
    }
    app.destroy();
    return 0;
}
