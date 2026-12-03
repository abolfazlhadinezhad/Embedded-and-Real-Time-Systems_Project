#pragma once

#include "CsvManager.h"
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
    void saveTaskSet();
    void loadTaskSet();
    void showTaskSet(CsvData data);
    void showSelectedJobs();
    void showStatus(const QString& message, bool error = false);

    std::array<QLineEdit*, InputCount> inputs_{};
    std::array<QLabel*, ResultCount> results_{};
    QPushButton* generate_{};
    QPushButton* save_{};
    QPushButton* load_{};
    QTableWidget* table_{};
    QLabel* status_{};
    CsvData displayed_;
    Metrics metrics_;
};

} // namespace phase1
