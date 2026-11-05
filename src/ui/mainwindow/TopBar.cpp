#include "ui/mainwindow/TopBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QTime>
#include <QTimer>
#include <QSysInfo>

#include "ui/theme/Theme.h"

namespace pulse::ui {

TopBar::TopBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("topBar"));
    setFixedHeight(56);

    auto *layout = new QHBoxLayout(this);
    const auto &m = theme::metrics();
    layout->setContentsMargins(m.pagePadding, 0, m.pagePadding, 0);
    layout->setSpacing(m.gap);

    auto *brand = new QLabel(QStringLiteral("PULSE"), this);
    brand->setObjectName(QStringLiteral("brandLabel"));
    layout->addWidget(brand);

    QString host = QSysInfo::machineHostName();
    if (host.isEmpty()) {
        host = QStringLiteral("localhost");
    }
    auto *hostLabel = new QLabel(
        QStringLiteral("%1  ·  Windows").arg(host), this);
    hostLabel->setObjectName(QStringLiteral("hostLabel"));
    layout->addWidget(hostLabel);

    layout->addStretch(1);

    auto *demo = new QLabel(QStringLiteral("DEMO"), this);
    demo->setObjectName(QStringLiteral("demoChip"));
    layout->addWidget(demo);

    m_clock = new QLabel(this);
    m_clock->setObjectName(QStringLiteral("clockLabel"));
    m_clock->setText(QTime::currentTime().toString(QStringLiteral("hh:mm:ss")));
    layout->addWidget(m_clock);

    m_clockTimer = new QTimer(this);
    m_clockTimer->setInterval(1000);
    connect(m_clockTimer, &QTimer::timeout, this, [this]() {
        m_clock->setText(QTime::currentTime().toString(QStringLiteral("hh:mm:ss")));
    });
    m_clockTimer->start();
}

} // namespace pulse::ui
