#pragma once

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
    std::array<QLineEdit*, 6> inputs_{};
    std::array<QLabel*, 7> results_{};
    QPushButton* generate_{};
    QPushButton* save_{};
    QPushButton* load_{};
    QTableWidget* table_{};
    QLabel* status_{};
};

} // namespace phase1
