#pragma once

#include "CsvManager.h"
#include "EdfScheduler.h"
#include "TaskMetrics.h"

#include <QMainWindow>

#include <array>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTabWidget;
class QScrollArea;

namespace phase1 {

struct AppFonts;
class GanttChart;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(const AppFonts& fonts);

private:
    enum Input { TaskCount, Target, MinPeriod, MaxPeriod, Seed, MaxAttempts, InputCount };
    enum Result { TargetValue, ActualValue, DifferenceValue, HyperperiodValue, TotalJobsValue,
                  AttemptsValue, SelectedJobsValue, ResultCount };
    enum Stat { AlgorithmStat, HyperperiodStat, JobsStat, CompletedStat, IncompleteStat, MissesStat,
                LateStat, PreemptionsStat, IdleStat, IdleRatioStat, BusyStat,
                TheoreticalStat, ObservedStat, AnalysisStat, StatCount };

    std::optional<Config> readConfig(QString& error) const;
    void generateTasks();
    void saveTaskSet();
    void loadTaskSet();
    void showTaskSet(CsvData data);
    void showSelectedJobs();
    void showStatus(const QString& message, bool error = false);
    void runSimulation();
    void showSchedule(phase2::Schedule schedule);

    std::array<QLineEdit*, InputCount> inputs_{};
    std::array<QLabel*, ResultCount> results_{};
    std::array<QLabel*, StatCount> stats_{};
    QPushButton* generate_{};
    QPushButton* save_{};
    QPushButton* load_{};
    QTableWidget* table_{};
    QTableWidget* scheduleTable_{};
    QTableWidget* jobsTable_{};
    QTableWidget* idleTable_{};
    GanttChart* gantt_{};
    QScrollArea* ganttScroll_{};
    QPushButton* simulate_{};
    QTabWidget* resultTabs_{};
    QTabWidget* phaseTabs_{};
    std::optional<phase2::Schedule> schedule_;
    QLabel* status_{};
    CsvData displayed_;
    Metrics metrics_;
};

} // namespace phase1
