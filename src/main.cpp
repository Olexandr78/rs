#include "frontend/MainWindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName("Olexandr78");
    QCoreApplication::setOrganizationDomain("github.com/Olexandr78");
    QCoreApplication::setApplicationName("RetroStation");

    QCommandLineParser parser;
    parser.setApplicationDescription("RetroStation console interface");
    parser.addHelpOption();
    QCommandLineOption kioskOption(
        "kiosk", "Start in full-screen console mode.");
    parser.addOption(kioskOption);
    parser.process(app);

    MainWindow window;
    window.show();

    if (parser.isSet(kioskOption))
        window.showFullScreen();

    return app.exec();
}
