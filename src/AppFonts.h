#pragma once

#include <QFont>

#include <optional>

class QApplication;

namespace phase1 {

struct AppFonts {
    QFont medium;
    QFont bold;
};

std::optional<AppFonts> configurePersianUi(QApplication& app);

} // namespace phase1
