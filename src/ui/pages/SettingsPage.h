#pragma once

#include "ui/pages/Page.h"

class QComboBox;

namespace pulse::ui {

class SettingsPage : public Page
{
    Q_OBJECT

public:
    explicit SettingsPage(QWidget *parent = nullptr);

    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    int samplingIntervalMs() const;
    void setSamplingIntervalMs(int ms);

private:
    QComboBox *m_interval = nullptr;
};

} // namespace pulse::ui
