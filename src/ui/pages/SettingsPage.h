#pragma once

#include "core/model/SystemSnapshot.h"
#include "core/settings/AppSettings.h"
#include "ui/pages/Page.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QSpinBox;
class QStackedWidget;

namespace pulse::ui {

/// 设置页：左侧分区导航 + 右侧卡片，改动立即生效并持久化。
class SettingsPage : public Page
{
    Q_OBJECT

public:
    explicit SettingsPage(QWidget *parent = nullptr);

    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    const core::AppSettings &settings() const { return m_settings; }

    /// 外部（托盘菜单 / 启动加载）同步设置到界面，不触发 settingsChanged。
    void applySettings(const core::AppSettings &settings);

    /// 同步开机自启的真实状态（来自平台注册表），不触发 autoStartRequested。
    void setAutoStartEnabled(bool enabled);

signals:
    void settingsChanged(const pulse::core::AppSettings &settings);

    /// 用户勾选/取消「开机自启」；由装配点执行注册表写入并在失败时回滚。
    void autoStartRequested(bool enabled);

private:
    void buildPages();
    void syncFromWidgets();
    void emitChanged();

    core::AppSettings m_settings;

    QListWidget *m_nav = nullptr;
    QStackedWidget *m_content = nullptr;

    QCheckBox *m_closeToTray = nullptr;
    QCheckBox *m_autoStart = nullptr;
    QCheckBox *m_taskbarEnabled = nullptr;
    QCheckBox *m_showCpu = nullptr;
    QCheckBox *m_showGpu = nullptr;
    QCheckBox *m_showMemory = nullptr;
    QCheckBox *m_showVram = nullptr;
    QComboBox *m_interval = nullptr;
    QComboBox *m_chartRange = nullptr;
    QCheckBox *m_alertEnabled = nullptr;
    QDoubleSpinBox *m_alertThreshold = nullptr;
    QSpinBox *m_alertCooldown = nullptr;
    QCheckBox *m_networkAlert = nullptr;
    QCheckBox *m_wifiBandAlert = nullptr;
    QCheckBox *m_diskAlert = nullptr;
    QDoubleSpinBox *m_diskThreshold = nullptr;
    QCheckBox *m_cpuAlert = nullptr;
    QLabel *m_aboutVersion = nullptr;
    QLabel *m_aboutStorage = nullptr;
};

} // namespace pulse::ui
