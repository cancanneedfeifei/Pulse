#pragma once

#include <QWidget>

#include "ui/widgets/HardwareVisual.h"

class QLabel;

namespace pulse::ui {

/// Shared frame for a per-page hardware illustration and real device summary.
class HardwareHero final : public QWidget
{
    Q_OBJECT

public:
    explicit HardwareHero(HardwareKind kind, QWidget *parent = nullptr);

    void setSummary(QString title, QString detail);
    void setActivity(const core::Metric<double> &percent);
    HardwareVisual *visual() const { return m_visual; }

private:
    HardwareVisual *m_visual = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_detail = nullptr;
};

} // namespace pulse::ui
