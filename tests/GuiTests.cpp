#include "AppFonts.h"
#include "MainWindow.h"
#include "TaskGenerator.h"

#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QGlyphRun>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRawFont>
#include <QStringList>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextLayout>
#include <QTimer>

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

void check(bool condition, std::string_view message)
{
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename Widget>
Widget& widget(QWidget& parent, const char* name)
{
    auto* found = parent.findChild<Widget*>(QString::fromLatin1(name));
    check(found != nullptr, name);
    return *found;
}

QRawFont checkFont(const QFont& selectedFont, const QString& resourcePath, QFont::Weight weight)
{
    const QRawFont selected = QRawFont::fromFont(selectedFont);
    const QRawFont expected(resourcePath, 20.0);
    check(selected.isValid() && expected.isValid(), "Both selected and supplied font faces must load");
    check(selected.weight() == weight, "Qt must select the requested IRANSansX weight");
    const auto outlines = expected.fontTable("glyf");
    check(!outlines.isEmpty() && selected.fontTable("glyf") == outlines,
          "Qt must select the exact supplied IRANSansX face");
    return expected;
}

void testFonts(const phase1::AppFonts& fonts)
{
    check(QApplication::layoutDirection() == Qt::RightToLeft, "Application layout must be RTL");
    const auto regular = checkFont(QApplication::font(), QStringLiteral(":/fonts/IRANSansX-Regular.ttf"),
                                   QFont::Normal);
    checkFont(fonts.medium, QStringLiteral(":/fonts/IRANSansX-Medium.ttf"), QFont::Medium);
    checkFont(fonts.bold, QStringLiteral(":/fonts/IRANSansX-Bold.ttf"), QFont::Bold);

    QTextLayout sample(QStringLiteral("\u0633\u0644\u0627\u0645"), QApplication::font());
    QTextOption option;
    option.setTextDirection(Qt::RightToLeft);
    sample.setTextOption(option);
    sample.beginLayout();
    sample.createLine().setLineWidth(500);
    sample.endLayout();

    const auto runs = sample.glyphRuns();
    check(runs.size() == 1 && runs.first().isRightToLeft(), "Persian sample must shape as one RTL run");
    const auto& run = runs.first();
    const auto glyphs = run.glyphIndexes();
    check(glyphs.size() == 3 && !glyphs.contains(0), "The Persian lam-alef pair must form a ligature");
    check(run.rawFont().fontTable("glyf") == regular.fontTable("glyf"), "Persian shaping must use IRANSansX");
}

void click(QPushButton& button)
{
    check(button.isEnabled(), "Action button must be enabled");
    QTest::mouseClick(&button, Qt::LeftButton);
}

QStringList snapshot(const QTableWidget& table)
{
    QStringList values;
    for (int row = 0; row < table.rowCount(); ++row) {
        for (int column = 0; column < table.columnCount(); ++column) {
            const auto* cell = table.item(row, column);
            check(cell != nullptr, "Every task table cell must be present");
            values.append(cell->text());
        }
    }
    return values;
}

void sendFilePath(QPushButton& button, QFileDialog::AcceptMode acceptMode, const QString& path)
{
    bool dialogHandled = false;
    bool expectedDialog = false;
    bool dialogUsesPersianLayout = false;
    bool timedOut = false;
    const auto outlines = QRawFont::fromFont(QApplication::font()).fontTable("glyf");
    QTimer driver;
    driver.setInterval(10);
    QObject::connect(&driver, &QTimer::timeout, &button, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (!dialog || !dialog->isVisible()) {
            return;
        }
        driver.stop();
        expectedDialog = dialog->acceptMode() == acceptMode && dialog->testOption(QFileDialog::DontUseNativeDialog);
        dialogUsesPersianLayout = dialog->layoutDirection() == Qt::RightToLeft
            && QRawFont::fromFont(dialog->font()).fontTable("glyf") == outlines;
        dialog->selectFile(path);
        dialogHandled = QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
    });

    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, &button, [&] {
        timedOut = true;
        for (auto* topLevel : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<QDialog*>(topLevel); dialog && dialog->isVisible()) {
                dialog->reject();
            }
        }
    });
    driver.start();
    watchdog.start(5000);
    click(button);
    check(dialogHandled && expectedDialog && !timedOut, "Expected file dialog must accept the requested path");
    check(dialogUsesPersianLayout, "File dialog must use RTL layout and the supplied application font");
}

void testWorkflow(phase1::MainWindow& window)
{
    auto& count = widget<QLineEdit>(window, "taskCount");
    auto& target = widget<QLineEdit>(window, "target");
    auto& minPeriod = widget<QLineEdit>(window, "minPeriod");
    auto& maxPeriod = widget<QLineEdit>(window, "maxPeriod");
    auto& seed = widget<QLineEdit>(window, "seed");
    auto& maxAttempts = widget<QLineEdit>(window, "maxAttempts");
    auto& generate = widget<QPushButton>(window, "generate");
    auto& save = widget<QPushButton>(window, "saveCsv");
    auto& load = widget<QPushButton>(window, "loadCsv");
    auto& simulate = widget<QPushButton>(window, "runEdf");
    auto& table = widget<QTableWidget>(window, "taskTable");
    auto& status = widget<QLabel>(window, "status");
    const auto result = [&window](const char* name) { return widget<QLabel>(window, name).text(); };
    const auto failed = [&status] { return status.property("error").toBool(); };

    check(window.layoutDirection() == Qt::RightToLeft, "Window must follow RTL layout");
    check(table.layoutDirection() == Qt::LeftToRight && table.columnCount() == 5,
          "Technical task table must retain the five columns in LTR order");
    check(table.rowCount() == 0 && !save.isEnabled() && load.isEnabled(), "Initial CSV action states");

    click(generate);
    check(!failed() && save.isEnabled() && table.rowCount() == 10, "Generate the default 10-task set");
    const auto baseline = snapshot(table);
    check(result("targetResult") == QStringLiteral("0.600000"), "Displayed default target utilization");
    check(result("actualResult") == QStringLiteral("0.603765"), "Displayed default total utilization");
    check(result("differenceResult") == QStringLiteral("0.003765"), "Displayed default utilization difference");
    check(result("hyperperiodResult") == QStringLiteral("3887563680"), "Displayed default hyperperiod");
    check(result("totalJobsResult") == QStringLiteral("1002855655"), "Displayed default total jobs");
    check(result("attemptsResult") == QStringLiteral("1"), "Displayed default attempt count");
    check(simulate.isEnabled(), "Valid oversized task sets can show an exact preflight resource report");
    click(simulate);
    check(failed() && status.text().contains(QStringLiteral("3887563680"))
          && status.text().contains(QStringLiteral("1002855655"))
          && status.text().contains(QStringLiteral("3917405.90 MiB"))
          && status.text().contains(QStringLiteral("۱۲۸ MiB"))
          && widget<QTableWidget>(window, "jobSummaryTable").rowCount() == 0,
          "Reject the default task set before allocation and display exact preflight totals");

    auto* sixth = table.item(5, 0);
    table.scrollToItem(sixth);
    QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, table.visualItemRect(sixth).center());
    check(result("selectedJobsResult") == QStringLiteral("39268320"), "Selecting a task updates its job count");

    const auto screenshot = qEnvironmentVariable("PHASE1_GUI_SCREENSHOT");
    if (!screenshot.isEmpty()) {
        QCoreApplication::processEvents();
        check(window.grab().save(screenshot), "Requested screenshot must be written");
    }

    click(generate);
    check(snapshot(table) == baseline, "Generating again with the same seed reproduces the displayed rows");

    count.setText(QStringLiteral("9"));
    click(generate);
    check(failed() && snapshot(table) == baseline && save.isEnabled(), "Invalid count preserves the prior result");
    count.setText(QStringLiteral("10"));
    minPeriod.setText(QStringLiteral("101"));
    click(generate);
    check(failed() && snapshot(table) == baseline, "Inverted period range preserves the prior result");

    minPeriod.setText(QStringLiteral("11"));
    maxPeriod.setText(QStringLiteral("11"));
    target.setText(QStringLiteral("0.96"));
    maxAttempts.setText(QStringLiteral("3"));
    click(generate);
    check(failed() && snapshot(table) == baseline, "Exhausted generation preserves the prior result");

    const QTemporaryDir directory;
    check(directory.isValid(), "CSV tests require a temporary directory");
    const auto savedPath = directory.filePath(QStringLiteral("phase1 export.csv"));
    sendFilePath(save, QFileDialog::AcceptSave, savedPath);
    check(!failed() && QFile::exists(savedPath), "Save action writes the displayed task set");

    count.setText(QStringLiteral("\u06f1\u06f1"));
    target.setText(QStringLiteral("\u06f0\u066b\u06f6\u06f5"));
    minPeriod.setText(QStringLiteral("\u06f3\u06f0"));
    maxPeriod.setText(QStringLiteral("\u06f9\u06f0"));
    seed.setText(QStringLiteral("\u06f4\u06f3\u06f2\u06f1"));
    maxAttempts.setText(QStringLiteral("\u06f8"));
    click(generate);
    check(!failed() && table.rowCount() == 11, "Generate a different task set using Persian input digits");
    const auto replacement = snapshot(table);
    const auto replacementCount = count.text();

    const auto corruptPath = directory.filePath(QStringLiteral("invalid.csv"));
    QFile corrupt(corruptPath);
    check(corrupt.open(QIODevice::WriteOnly) && corrupt.write("unexpected,header\n1,2\n") > 0,
          "Create an invalid CSV fixture");
    corrupt.close();
    sendFilePath(load, QFileDialog::AcceptOpen, corruptPath);
    check(failed() && snapshot(table) == replacement && count.text() == replacementCount,
          "Invalid CSV preserves the prior set and settings");

    sendFilePath(load, QFileDialog::AcceptOpen, savedPath);
    check(!failed() && snapshot(table) == baseline && save.isEnabled(), "Loading restores the saved task set");
    check(count.text().toInt() == 10 && target.text().toDouble() == 0.6 && minPeriod.text().toInt() == 20
          && maxPeriod.text().toInt() == 100 && seed.text().toUInt() == 12345 && maxAttempts.text().toInt() == 10000,
          "Loading restores the complete configuration associated with the saved task set");
    check(result("totalJobsResult") == QStringLiteral("1002855655"), "Loading recomputes the saved set's metrics");
}

void testPhase2Workflow(phase1::MainWindow& window)
{
    auto& count = widget<QLineEdit>(window, "taskCount");
    auto& target = widget<QLineEdit>(window, "target");
    auto& minimum = widget<QLineEdit>(window, "minPeriod");
    auto& maximum = widget<QLineEdit>(window, "maxPeriod");
    auto& seed = widget<QLineEdit>(window, "seed");
    auto& attempts = widget<QLineEdit>(window, "maxAttempts");
    auto& generate = widget<QPushButton>(window, "generate");
    auto& simulate = widget<QPushButton>(window, "runEdf");
    auto& status = widget<QLabel>(window, "status");
    auto& taskTable = widget<QTableWidget>(window, "taskTable");
    count.setText(QStringLiteral("10"));
    target.setText(QStringLiteral("0.60"));
    minimum.setText(QStringLiteral("20"));
    maximum.setText(QStringLiteral("21"));
    seed.setText(QStringLiteral("12345"));
    attempts.setText(QStringLiteral("10000"));
    click(generate);
    check(!status.property("error").toBool()
          && widget<QLabel>(window, "hyperperiodResult").text() == QStringLiteral("420")
          && widget<QLabel>(window, "totalJobsResult").text() == QStringLiteral("205"),
          "Existing Phase 1 generator supplies the reproducible 20-to-21-tick demo task set");
    click(simulate);
    check(!status.property("error").toBool(), "Run the compact generated EDF demonstration");
    check(widget<QLabel>(window, "stat1").text() == QStringLiteral("420")
          && widget<QLabel>(window, "stat2").text() == QStringLiteral("205")
          && widget<QLabel>(window, "stat3").text() == QStringLiteral("205")
          && widget<QLabel>(window, "stat5").text() == QStringLiteral("0")
          && widget<QLabel>(window, "stat6").text() == QStringLiteral("0")
          && widget<QLabel>(window, "stat7").text() == QStringLiteral("1")
          && widget<QLabel>(window, "stat11").text() == QStringLiteral("58.33%")
          && widget<QLabel>(window, "stat12").text() == QStringLiteral("58.33%"),
          "Demonstration statistics match the generated task set");
    check(widget<QTableWidget>(window, "jobSummaryTable").rowCount() == 205
          && widget<QTableWidget>(window, "scheduleTable").rowCount() > 0
          && widget<QTableWidget>(window, "idleTable").rowCount() > 0,
          "Generated simulation populates the complete job, schedule, and idle reports");
    check(widget<QWidget>(window, "ganttChart").minimumWidth() >= 1000
          && widget<QTabWidget>(window, "scheduleResultsTabs").count() == 4,
          "The Gantt chart uses the scheduler output and is available with the report tabs");
    const QString screenshot = qEnvironmentVariable("PHASE2_GUI_SCREENSHOT");
    if (!screenshot.isEmpty()) {
        QCoreApplication::processEvents();
        check(window.grab().save(screenshot), "Capture the completed scheduling dashboard");
    }

    const QString output = qEnvironmentVariable("PHASE2_DEMO_CSV_PATH");
    if (!output.isEmpty()) {
        phase1::Config config;
        config.taskCount = 10; config.target = 0.60; config.minPeriod = 20; config.maxPeriod = 21;
        config.seed = 12345; config.maxAttempts = 10000;
        const auto generated = phase1::generateTasks(config);
        check(generated.tasks.size() == 10 && generated.attempts == 1,
              "The preserved demo set is generated once by Phase 1");
        for (int row = 0; row < taskTable.rowCount(); ++row) {
            const auto& task = generated.tasks[static_cast<std::size_t>(row)];
            check(taskTable.item(row, 0)->text().toInt() == task.id
                  && taskTable.item(row, 1)->text().toInt() == task.execution
                  && taskTable.item(row, 2)->text().toInt() == task.period
                  && task.deadline == task.period && task.offset == 0,
                  "Preserved CSV tasks match the unmodified generated Phase 1 GUI table");
        }
        phase1::CsvData saved{config, generated.tasks, generated.attempts};
        QString error;
        check(phase1::saveCsv(output, saved, error), "Preserve actual Phase 1 demo task set as CSV");
        phase1::CsvData restored;
        check(phase1::loadCsv(output, restored, error) && restored.config.seed == 12345
              && restored.tasks.size() == 10 && restored.attempts == generated.attempts,
              "Reload the exact generated demo CSV");
    }
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setStyle(QStringLiteral("Fusion"));
    try {
        check(QApplication::platformName() == QStringLiteral("windows"), "GUI test requires the Windows platform");
        const auto fonts = phase1::configurePersianUi(app);
        check(fonts.has_value(), "Qt must load the supplied IRANSansX fonts");
        testFonts(*fonts);

        phase1::MainWindow window(*fonts);
        window.show();
        check(QTest::qWaitForWindowExposed(&window), "The application window must be visible");
        testWorkflow(window);
        testPhase2Workflow(window);
        std::cout << "Phase 1 and Phase 2 Windows GUI tests passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
