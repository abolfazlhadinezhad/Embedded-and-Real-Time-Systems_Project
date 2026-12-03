#include "AppFonts.h"
#include "MainWindow.h"

#include <QApplication>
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

    phase1::MainWindow window(*fonts);
    window.show();

    return app.exec();
}
