#include <QApplication>

#include "ui/mainwindow/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pulse"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    pulse::ui::MainWindow window;
    window.show();

    return QApplication::exec();
}
