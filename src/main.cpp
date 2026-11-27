#include "Application/Application.h"
#include "Gui/ParkingWindow.h"

int main(int argc, char** argv) {
    psd::Application application;
    psd::ParkingWindow window(application);
    window.init(argc, argv);
    while (window.update()) {
    }
    window.destroy();
    return 0;
}
