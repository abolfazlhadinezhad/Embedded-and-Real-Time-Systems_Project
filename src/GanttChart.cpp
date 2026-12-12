#include "GanttChart.h"

#include <QPaintEvent>
#include <QPainter>
#include <QPolygonF>

#include <algorithm>
#include <cmath>
#include <limits>

namespace phase1 {
namespace {

std::uint64_t tickInterval(std::uint64_t hyperperiod)
{
    constexpr auto labelCount = 25ULL;
    const auto raw = hyperperiod / labelCount + (hyperperiod % labelCount != 0);
    std::uint64_t scale = 1;
    while (scale <= raw / 10 && scale <= std::numeric_limits<std::uint64_t>::max() / 10) {
        scale *= 10;
    }
    for (const auto multiplier : {1ULL, 2ULL, 5ULL, 10ULL}) {
        if (multiplier >= raw / scale + (raw % scale != 0)) return multiplier * scale;
    }
    return 10 * scale;
}

QColor jobColor(const phase2::Job& job)
{
    const auto hue = static_cast<int>((static_cast<std::uint64_t>(job.taskId) * 67
                                      + job.index * 19) % 360);
    return QColor::fromHsv(hue, 115, 235);
}

} // namespace

GanttChart::GanttChart(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("ganttChart"));
    setLayoutDirection(Qt::LeftToRight);
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Base);
}

void GanttChart::setSchedule(const phase2::Schedule* schedule)
{
    schedule_ = schedule;
    long double requested = 1000.0L;
    if (schedule && schedule->hyperperiod != 0) {
        requested = std::max(1000.0L, static_cast<long double>(schedule->hyperperiod) * 8.0L + 80.0L);
    }
    contentWidth_ = static_cast<int>(std::min(requested, 200000.0L));
    setMinimumWidth(contentWidth_);
    resize(contentWidth_, sizeHint().height());
    update();
}

QSize GanttChart::sizeHint() const
{
    return {contentWidth_, 156};
}

void GanttChart::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), palette().base());
    painter.setPen(QColor(74, 91, 110));
    if (!schedule_ || schedule_->hyperperiod == 0) {
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("اجرای شبیه‌سازی برای نمایش نمودار"));
        return;
    }

    constexpr qreal left = 42.0;
    constexpr qreal right = 26.0;
    constexpr qreal axisY = 63.0;
    constexpr qreal barY = 72.0;
    constexpr qreal barHeight = 40.0;
    const qreal available = std::max(1.0, static_cast<qreal>(width()) - left - right);
    const long double hyperperiod = static_cast<long double>(schedule_->hyperperiod);
    const auto xFor = [&](phase2::Tick tick) {
        return left + static_cast<qreal>(static_cast<long double>(tick) / hyperperiod * available);
    };
    painter.setPen(QColor(45, 65, 85));
    painter.drawText(QPointF(left, 20),
        QStringLiteral("Hyperperiod [0, %1) ticks").arg(static_cast<qulonglong>(schedule_->hyperperiod)));

    const auto idleBox = QRectF(width() - 236, 8, 18, 14);
    painter.fillRect(idleBox, QColor(208, 218, 230));
    painter.setPen(QColor(91, 107, 123));
    painter.drawRect(idleBox);
    painter.drawText(QPointF(width() - 211, 20), QStringLiteral("Idle"));
    const auto preemptedBox = QRectF(width() - 140, 8, 18, 14);
    painter.fillRect(preemptedBox, QBrush(QColor(130, 176, 222), Qt::BDiagPattern));
    painter.setPen(QColor(45, 75, 110));
    painter.drawRect(preemptedBox);
    painter.drawText(QPointF(width() - 115, 20), QStringLiteral("Preempted job"));

    const auto interval = tickInterval(schedule_->hyperperiod);
    painter.setFont(QFont(painter.font().family(), painter.font().pointSize() - 1));
    for (std::uint64_t tick = 0;;) {
        const qreal x = xFor(tick);
        painter.setPen(QColor(225, 231, 239));
        painter.drawLine(QPointF(x, axisY), QPointF(x, barY + barHeight + 2));
        painter.setPen(QColor(74, 91, 110));
        painter.drawLine(QPointF(x, axisY - 4), QPointF(x, axisY + 4));
        const auto label = QString::number(static_cast<qulonglong>(tick));
        const qreal labelWidth = painter.fontMetrics().horizontalAdvance(label);
        painter.drawText(QPointF(std::clamp(x - labelWidth / 2, 0.0,
                                            static_cast<qreal>(width()) - labelWidth), 51.0), label);
        if (tick > schedule_->hyperperiod - std::min(interval, schedule_->hyperperiod)) break;
        tick += interval;
    }
    const qreal axisEnd = xFor(schedule_->hyperperiod);
    painter.setPen(QPen(QColor(74, 91, 110), 1.25));
    painter.drawLine(QPointF(left, axisY), QPointF(axisEnd, axisY));

    for (const auto& segment : schedule_->segments) {
        const qreal x1 = xFor(segment.start);
        const qreal x2 = xFor(segment.end);
        const auto bounds = QRectF(x1, barY, std::max(1.0, x2 - x1), barHeight);
        QColor fill(208, 218, 230);
        bool preempted = false;
        if (segment.job) {
            const auto index = *segment.job;
            fill = jobColor(schedule_->jobs[index]);
            preempted = schedule_->preemptedJobs[index];
        }
        painter.fillRect(bounds, preempted ? QBrush(fill, Qt::BDiagPattern) : QBrush(fill));
        painter.setPen(segment.job ? fill.darker(155) : QColor(125, 140, 155));
        painter.drawRect(bounds);
        const qreal textWidth = painter.fontMetrics().horizontalAdvance(segment.job
            ? QString::fromStdString(schedule_->jobs[*segment.job].id()) : QStringLiteral("Idle"));
        if (bounds.width() >= textWidth + 10) {
            painter.setPen(QColor(27, 43, 60));
            const QString label = segment.job
                ? QString::fromStdString(schedule_->jobs[*segment.job].id()) : QStringLiteral("Idle");
            painter.drawText(bounds, Qt::AlignCenter, label);
        }
    }
}

} // namespace phase1
