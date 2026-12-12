#pragma once

#include "EdfScheduler.h"

#include <QWidget>

namespace phase1 {

class GanttChart final : public QWidget {
public:
    explicit GanttChart(QWidget* parent = nullptr);
    void setSchedule(const phase2::Schedule* schedule);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const phase2::Schedule* schedule_ = nullptr;
    int contentWidth_ = 1000;
};

} // namespace phase1
