#include <QApplication>
#include "MainWindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("SystemPulse");
    app.setOrganizationName("SystemPulse");
    MainWindow window;
    window.resize(1180, 780);
    window.show();
    return app.exec();
}
