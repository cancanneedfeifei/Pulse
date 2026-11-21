#include "ui/widgets/TaskbarMonitor.h"

#include <QGuiApplication>
#include <QPainter>
#include <QScreen>
#include <QTimer>

#include "core/model/SystemSnapshot.h"
#include "core/format/UnitFormat.h"
#include "ui/theme/Theme.h"

namespace pulse::ui {
namespace {

constexpr int kBottomPadding = 3;
constexpr int kFullscreenBandHeight = 40;
constexpr int kTopPadding = 3;
constexpr int kLineSpacing = 1;

QString percentText(const core::Metric<double> &metric, int decimals)
{
    if (!metric.value.has_value()) {
        return QStringLiteral("N/A");
    }
    return QString::number(*metric.value, 'f', decimals) + QStringLiteral("%");
}

QString celsiusText(const core::Metric<double> &metric)
{
    if (!metric.value.has_value()) {
        return QStringLiteral("N/A");
    }
    return QString::number(*metric.value, 'f', 0) + QStringLiteral("°C");
}

QString gbBytes(quint64 bytes)
{
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1)
           + QStringLiteral("G");
}

QString gbText(const core::Metric<quint64> &metric)
{
    if (!metric.value.has_value()) {
        return QStringLiteral("N/A");
    }
    return gbBytes(*metric.value);
}


const core::GpuInfo *displayGpu(const core::SystemSnapshot &snapshot)
{
    if (snapshot.gpus.empty()) {
        return nullptr;
    }
    // 优先独立显卡（NVIDIA/AMD），否则第一块
    for (const auto &gpu : snapshot.gpus) {
        if (gpu.vendorId == 0x10DE || gpu.vendorId == 0x1002) {
            return &gpu;
        }
    }
    return &snapshot.gpus.front();
}

void add(QVector<TaskbarMonitor::Segment> &line, const QString &text, TaskbarMonitor::SegmentKind kind)
{
    line.push_back(TaskbarMonitor::Segment{text, kind});
}

} // namespace

TaskbarMonitor::TaskbarMonitor(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("taskbarMonitor"));
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);

    QFont labelFont = font();
    labelFont.setFamily(QStringLiteral("Cascadia Mono"));
    labelFont.setStyleHint(QFont::Monospace);
    labelFont.setPointSizeF(8.5);
    setFont(labelFont);

    m_positionTimer = new QTimer(this);
    m_positionTimer->setInterval(1500);
    connect(m_positionTimer, &QTimer::timeout, this, &TaskbarMonitor::reposition);
    m_positionTimer->start();
}

void TaskbarMonitor::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_snapshot = snapshot;
    m_hasSnapshot = true;
    rebuildLines();
}

void TaskbarMonitor::setDisplayOptions(const DisplayOptions &options)
{
    m_options = options;
    rebuildLines();
}

void TaskbarMonitor::rebuildLines()
{
    if (!m_hasSnapshot) {
        return;
    }
    m_lines = buildLines(m_snapshot, m_options);
    resize(sizeHint());
    update();
}

QVector<QVector<TaskbarMonitor::Segment>> TaskbarMonitor::buildLines(const core::SystemSnapshot &snapshot)
{
    return buildLines(snapshot, DisplayOptions{});
}

QVector<QVector<TaskbarMonitor::Segment>> TaskbarMonitor::buildLines(const core::SystemSnapshot &snapshot,
                                                                    const DisplayOptions &options)
{
    QVector<Segment> first;
    QVector<Segment> second;

    if (options.cpu) {
        add(first, QStringLiteral("CPU "), SegmentKind::Label);
        add(first, percentText(snapshot.cpu.usagePercent, 1), SegmentKind::Primary);
        add(first, QStringLiteral(" "), SegmentKind::Label);
        add(first, celsiusText(snapshot.cpu.temperatureC), SegmentKind::Label);
    }

    const core::GpuInfo *gpu = displayGpu(snapshot);
    if (options.gpu) {
        if (!first.isEmpty()) {
            add(first, QStringLiteral("  "), SegmentKind::Label);
        }
        add(first, QStringLiteral("GPU "), SegmentKind::Label);
        add(first, gpu != nullptr ? percentText(gpu->usagePercent, 1) : QStringLiteral("N/A"),
            SegmentKind::Accent);
        add(first, QStringLiteral(" "), SegmentKind::Label);
        add(first, gpu != nullptr ? celsiusText(gpu->temperatureC) : QStringLiteral("N/A"),
            SegmentKind::Label);
    }

    if (options.memory) {
        add(second, QStringLiteral("内存 "), SegmentKind::Label);
        add(second,
            snapshot.memory.usedBytes.value.has_value() && snapshot.memory.totalBytes > 0
                ? gbText(snapshot.memory.usedBytes) + QStringLiteral("/")
                      + gbBytes(snapshot.memory.totalBytes)
                : QStringLiteral("N/A"),
            SegmentKind::Primary);
    }

    if (options.vram) {
        if (!second.isEmpty()) {
            add(second, QStringLiteral("  "), SegmentKind::Label);
        }
        add(second, QStringLiteral("VRAM "), SegmentKind::Label);
        add(second,
            gpu != nullptr && gpu->vramUsedBytes.value.has_value()
                    && gpu->vramTotalBytes.value.has_value()
                ? gbText(gpu->vramUsedBytes) + QStringLiteral("/") + gbText(gpu->vramTotalBytes)
                : QStringLiteral("N/A"),
            SegmentKind::Primary);
    }
    return {first, second};
}

QSize TaskbarMonitor::sizeHint() const
{
    const QFontMetrics fm(font());
    int width = 0;
    for (const auto &line : m_lines) {
        int lineWidth = 0;
        for (const auto &segment : line) {
            lineWidth += fm.horizontalAdvance(segment.text);
        }
        width = qMax(width, lineWidth);
    }
    const int height = fm.height() * 2 + kLineSpacing + kTopPadding + kBottomPadding;
    return {width + 8, qMax(height, 26)};
}

QRect TaskbarMonitor::taskbarRect() const
{
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen == nullptr) {
        return {};
    }
    const QRect geo = screen->geometry();
    const QRect avail = screen->availableGeometry();

    if (avail.bottom() < geo.bottom()) {
        return {geo.left(), avail.bottom() + 1, geo.width(), geo.bottom() - avail.bottom()};
    }
    if (avail.top() > geo.top()) {
        return {geo.left(), geo.top(), geo.width(), avail.top() - geo.top()};
    }
    // 任务栏不可见（全屏应用或自动隐藏）：退化到屏幕底部条带，
    // 这样无边框全屏游戏里仍能显示；独占全屏（exclusive fullscreen）无法覆盖。
    return {geo.left(), geo.bottom() - kFullscreenBandHeight + 1, geo.width(), kFullscreenBandHeight};
}

void TaskbarMonitor::setActive(bool active)
{
    m_active = active;
    if (!active) {
        hide();
        return;
    }
    reposition();
}

void TaskbarMonitor::reposition()
{
    if (!m_active) {
        hide();
        return;
    }

    const QRect bar = taskbarRect();
    if (bar.height() < 24 || bar.width() < 400) {
        hide();
        return;
    }

    const QSize hint = sizeHint();
    const int height = qMax(hint.height(), 24);
    const int x = bar.right() - hint.width() + 1;   // 最右侧顶格
    const int y = bar.top() - height;               // 贴在任务栏上沿

    setGeometry(x, y, hint.width(), height);
    if (!isVisible()) {
        show();
    }
    raise();
}


void TaskbarMonitor::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    reposition();
}

void TaskbarMonitor::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    if (m_lines.isEmpty()) {
        return;
    }

    const auto &c = theme::colors();
    QPainter painter(this);
    // 透明窗口必须显式清空上一帧，否则任务栏上会残留旧文字
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setFont(font());

    const QFontMetrics fm(font());
    int y = kTopPadding + fm.ascent();
    int x = 4;

    // 先画一层深色投影（不画背景），保证在浅色壁纸上也能看清
    painter.setPen(QColor(0, 0, 0, 160));
    int shadowY = y;
    for (const auto &line : m_lines) {
        int shadowX = 5;
        for (const auto &segment : line) {
            painter.drawText(shadowX, shadowY + 1, segment.text);
            shadowX += fm.horizontalAdvance(segment.text);
        }
        shadowY += fm.height() + kLineSpacing;
    }

    for (const auto &line : m_lines) {
        x = 4;
        for (const auto &segment : line) {
            QColor color = c.text;
            switch (segment.kind) {
            case SegmentKind::Label: color = c.text.lighter(115); break;
            case SegmentKind::Primary: color = c.primary; break;
            case SegmentKind::Accent: color = c.cyan; break;
            case SegmentKind::NetUp: color = c.purple; break;
            case SegmentKind::NetDown: color = c.cyan; break;
            }
            painter.setPen(color);
            painter.drawText(x, y, segment.text);
            x += fm.horizontalAdvance(segment.text);
        }
        y += fm.height() + kLineSpacing;
    }
}

} // namespace pulse::ui
