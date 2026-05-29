#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Sandbox"));
    QApplication::setOrganizationName(QStringLiteral("SandboxGame"));

    MainWindow window;
    window.show();

    return app.exec();
}