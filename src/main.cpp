#include "frontend/MainWindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName("Olexandr78");
    QCoreApplication::setOrganizationDomain("github.com/Olexandr78");
    QCoreApplication::setApplicationName("RetroStation");

    MainWindow window;
    window.show();

    return app.exec();
}
