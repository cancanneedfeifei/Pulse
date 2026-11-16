#include "ui/pages/SettingsPage.h"

#include <QComboBox>
#include <QLabel>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"

namespace pulse::ui {
namespace {
constexpr int kIntervals[] = {500, 1000, 2000, 5000};
} // namespace

SettingsPage::SettingsPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("settingsPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("设置"), this));

    auto *appearance = new SectionPanel(QStringLiteral("外观"), this);
    auto *appearanceText = new QLabel(QStringLiteral("深色主题（当前唯一主题）"), this);
    appearanceText->setObjectName(QStringLiteral("settingsNote"));
    appearance->setContent(appearanceText);
    outer->addWidget(appearance);

    auto *sampling = new SectionPanel(QStringLiteral("采样间隔"), this);
    m_interval = new QComboBox(this);
    m_interval->setObjectName(QStringLiteral("samplingInterval"));
    for (int ms : kIntervals) {
        m_interval->addItem(QStringLiteral("%1 ms").arg(ms), ms);
    }
    m_interval->setCurrentIndex(1);
    sampling->setContent(m_interval);
    outer->addWidget(sampling);

    auto *about = new SectionPanel(QStringLiteral("关于"), this);
    auto *aboutText = new QLabel(QStringLiteral("Pulse 0.1.0 · 演示版本"), this);
    aboutText->setObjectName(QStringLiteral("settingsNote"));
    about->setContent(aboutText);
    outer->addWidget(about);

    outer->addStretch(1);
}

void SettingsPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    Q_UNUSED(snapshot);
}

int SettingsPage::samplingIntervalMs() const
{
    return m_interval->currentData().toInt();
}

void SettingsPage::setSamplingIntervalMs(int ms)
{
    const int index = m_interval->findData(ms);
    if (index >= 0) {
        m_interval->setCurrentIndex(index);
    }
}

} // namespace pulse::ui
