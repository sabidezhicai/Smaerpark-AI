#include "Gui/ParkingWindow.h"

#include <QApplication>
#include <QStringList>

#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    QApplication app(argc, argv);
    psd::ParkingWindow window;
    window.show();
    window.start(app.arguments().contains(QStringLiteral("--selftest")));
    return app.exec();
}
