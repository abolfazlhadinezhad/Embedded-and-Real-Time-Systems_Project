#include "AppFonts.h"

#include <QApplication>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));

    const auto fonts = phase1::configurePersianUi(app);
    if (!fonts) {
        QMessageBox::critical(nullptr, QStringLiteral("Periodic Task Generator"),
                              QStringLiteral("The bundled IRANSansX fonts could not be loaded."));
        return 1;
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("تولید مجموعه تسک‌های دوره‌ای"));
    auto* label = new QLabel(QStringLiteral("تولید مجموعه تسک‌های دوره‌ای"));
    label->setFont(fonts->bold);
    label->setAlignment(Qt::AlignCenter);
    window.setCentralWidget(label);
    window.resize(980, 680);
    window.show();

    return app.exec();
}
