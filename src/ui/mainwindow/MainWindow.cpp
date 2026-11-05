#include "ui/mainwindow/MainWindow.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace pulse::ui {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Pulse"));
    setMinimumSize(960, 600);
    resize(1280, 720);

    auto *placeholder = new QLabel(QStringLiteral("PULSE"), this);
    placeholder->setAlignment(Qt::AlignCenter);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(placeholder);

    setCentralWidget(central);
}

} // namespace pulse::ui
