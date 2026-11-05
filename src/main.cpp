#include <QApplication>

#include "app/DemoSnapshot.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/theme/Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pulse"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    app.setStyleSheet(pulse::ui::theme::loadStyleSheet());

    pulse::ui::MainWindow window;
    window.setSnapshot(pulse::app::demoSnapshot());
    window.show();

    return QApplication::exec();
}
