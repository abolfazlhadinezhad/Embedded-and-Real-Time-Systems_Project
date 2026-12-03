#pragma once

#include "TaskMetrics.h"

#include <QMainWindow>

#include <array>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace phase1 {

struct AppFonts;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(const AppFonts& fonts);

private:
    enum Input { TaskCount, Target, MinPeriod, MaxPeriod, Seed, MaxAttempts, InputCount };
    enum Result { TargetValue, ActualValue, DifferenceValue, HyperperiodValue, TotalJobsValue,
                  AttemptsValue, SelectedJobsValue, ResultCount };

    std::optional<Config> readConfig(QString& error) const;
    void generateTasks();
    void showTaskSet(const Config& config, std::vector<Task> tasks, int attempts);
    void showSelectedJobs();
    void showStatus(const QString& message, bool error = false);

    std::array<QLineEdit*, InputCount> inputs_{};
    std::array<QLabel*, ResultCount> results_{};
    QPushButton* generate_{};
    QPushButton* save_{};
    QPushButton* load_{};
    QTableWidget* table_{};
    QLabel* status_{};
    Config displayedConfig_;
    std::vector<Task> displayedTasks_;
    int displayedAttempts_ = 0;
    Metrics metrics_;
};

} // namespace phase1
