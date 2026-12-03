#include <QApplication>
#include <QMainWindow>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Periodic Task Generator"));
    window.resize(980, 680);
    window.show();

    return app.exec();
}
