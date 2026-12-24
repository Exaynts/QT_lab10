#include <QApplication>
#include <QCoreApplication>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);

    // Имена организации и приложения должны быть заданы до создания MainWindow:
    // от них зависит путь QStandardPaths::AppDataLocation.
    QCoreApplication::setOrganizationName(QStringLiteral("SKFU"));
    QCoreApplication::setApplicationName(QStringLiteral("FileManager"));

    MainWindow window;
    window.show();
    return application.exec();
}
