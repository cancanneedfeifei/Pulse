#pragma once

#include <QWidget>

#include "core/model/DataStatus.h"

namespace pulse::ui {

enum class HardwareKind { Processor, GraphicsCard, Memory, Storage, Network, Power };
enum class StorageVisualKind { Generic, Ssd, Hdd };

/// A small, scalable hardware illustration rendered locally with QPainter.
class HardwareVisual final : public QWidget
{
    Q_OBJECT

public:
    explicit HardwareVisual(HardwareKind kind, QWidget *parent = nullptr);

    HardwareKind hardwareKind() const { return m_kind; }
    void setActivity(const core::Metric<double> &percent);
    void setStorageKind(StorageVisualKind kind);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    HardwareKind m_kind;
    core::Metric<double> m_activity;
    StorageVisualKind m_storageKind = StorageVisualKind::Generic;
};

} // namespace pulse::ui
