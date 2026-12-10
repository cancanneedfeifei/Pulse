#pragma once

#include <vector>

#include <QWidget>

#include "core/model/DataStatus.h"
#include "ui/NavId.h"
#include "ui/widgets/LineChart.h"

class QLabel;
class QVBoxLayout;

namespace pulse::ui {

class HardwareVisual;

/// Overview 卡片：标题 + 主值 + 次值 + 可选迷你趋势；整卡可点击。
class MetricCard : public QWidget
{
    Q_OBJECT

public:
    MetricCard(QString title, NavId target, QWidget *parent = nullptr);

    void setPrimary(const core::Metric<double> &value, QString unit, int decimals = 0);
    void setSecondaryText(QString text);
    /// 对照值（如"较 5 分钟均值 ↑ 12%"）；空字符串隐藏。
    void setReference(QString text, bool warn = false);
    void setSecondaryMeter(const core::Metric<double> &percent);
    void setSecondaryMeterVisible(bool visible);
    void setFooter(QString text);
    void setSpark(std::vector<Series> series);
    void setActivity(const core::Metric<double> &percent);

    QString primaryText() const;
    NavId target() const { return m_target; }

signals:
    void navigateRequested(pulse::ui::NavId id);

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    NavId m_target;
    QLabel *m_title = nullptr;
    QLabel *m_primary = nullptr;
    QLabel *m_unit = nullptr;
    QLabel *m_secondary = nullptr;
    QLabel *m_reference = nullptr;
    QWidget *m_meterHost = nullptr;
    QLabel *m_footer = nullptr;
    LineChart *m_spark = nullptr;
    HardwareVisual *m_visual = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QVBoxLayout *m_layout = nullptr;
};

} // namespace pulse::ui
