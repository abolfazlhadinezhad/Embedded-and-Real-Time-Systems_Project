#include "MainWindow.h"

#include "AppFonts.h"
#include "GanttChart.h"
#include "TaskGenerator.h"

#include <QAbstractItemView>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QVBoxLayout>

#include <cmath>
#include <limits>
#include <new>
#include <utility>

namespace phase1 {
namespace {

constexpr auto windowStyleSheet = R"(
    QWidget#workspace { background: #edf2f7; color: #17283e; }
    QFrame[card="true"] { background: white; border: 1px solid #d5deea; border-radius: 12px; }
    QLabel[heading="true"] { color: #18395b; }
    QLineEdit { background: #f9fbfe; color: #182b44; border: 1px solid #bdcadd;
                border-radius: 5px; padding: 3px 8px; selection-background-color: #21589e; }
    QLineEdit:focus { border: 1px solid #2862a8; background: white; }
    QPushButton { background: #edf3fa; border: 1px solid #bfcee0; color: #18395b;
                  border-radius: 6px; padding: 5px 8px; }
    QPushButton:hover { background: #dce9f8; }
    QPushButton:pressed { background: #ccdff6; }
    QPushButton:focus { border-color: #2560a5; }
    QPushButton#generate { background: #21558f; color: white; border-color: #21558f; }
    QPushButton#generate:hover { background: #194774; }
    QPushButton#generate:focus { border-color: #83b9ff; }
    QPushButton:disabled { background: #f0f3f7; color: #687889; border-color: #dce3eb; }
    QTableWidget { background: white; alternate-background-color: #f3f7fc; color: #182b44;
                   border: 1px solid #d5deea; border-radius: 5px;
                   selection-background-color: #d6e8fe; selection-color: #142e4c; }
    QHeaderView::section { color: #294f78; background: #e9f1fb; border: none;
                           border-bottom: 1px solid #c9daef; padding: 6px; }
    QLabel#status { background: #e2edf9; color: #1d456d; border-radius: 6px; padding: 6px 12px; }
    QLabel#status[error="true"] { background: #fbeae7; color: #8d2922; }
)";

struct FieldLabel {
    const char* name;
    QString label;
};

const std::array<FieldLabel, 6> inputFields{{
    {"taskCount", QStringLiteral("تعداد تسک‌ها")},
    {"target", QStringLiteral("بهره‌وری هدف")},
    {"minPeriod", QStringLiteral("کمترین دوره (تیک)")},
    {"maxPeriod", QStringLiteral("بیشترین دوره (تیک)")},
    {"seed", QStringLiteral("بذر تصادفی")},
    {"maxAttempts", QStringLiteral("حداکثر تعداد تلاش")}
}};

const std::array<FieldLabel, 7> resultFields{{
    {"targetResult", QStringLiteral("بهره‌وری هدف")},
    {"actualResult", QStringLiteral("بهره‌وری واقعی")},
    {"differenceResult", QStringLiteral("اختلاف بهره‌وری")},
    {"hyperperiodResult", QStringLiteral("ابر‌دوره (تیک)")},
    {"totalJobsResult", QStringLiteral("تعداد کل کارها")},
    {"attemptsResult", QStringLiteral("تعداد تلاش‌های تولید")},
    {"selectedJobsResult", QStringLiteral("کارهای تسک انتخاب‌شده")}
}};

QVBoxLayout* makeCard(QVBoxLayout* parent, const QString& title, const QFont& font, int stretch = 0)
{
    auto* card = new QFrame;
    card->setProperty("card", true);
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(15, 11, 15, 13);
    layout->setSpacing(8);

    auto* heading = new QLabel(title);
    heading->setProperty("heading", true);
    heading->setFont(font);
    layout->addWidget(heading);
    parent->addWidget(card, stretch);
    return layout;
}

QString configErrorText(ConfigError error)
{
    switch (error) {
    case ConfigError::TaskCount:
        return QStringLiteral("تعداد تسک‌ها باید عددی صحیح و حداقل ۱۰ باشد.");
    case ConfigError::Target:
        return QStringLiteral("بهره‌وری هدف باید عددی بزرگ‌تر از صفر و حداکثر ۱ باشد.");
    case ConfigError::Periods:
        return QStringLiteral("دوره‌ها باید اعداد صحیح مثبت باشند و کمینه نباید از بیشینه بزرگ‌تر باشد.");
    case ConfigError::Attempts:
        return QStringLiteral("حداکثر تعداد تلاش باید عددی صحیح و مثبت باشد.");
    case ConfigError::Unreachable:
        return QStringLiteral("حتی با کوچک‌ترین زمان اجرا و بیشترین دوره، بهره‌وری از محدودهٔ مجاز بالاتر است.");
    case ConfigError::None:
        return {};
    }
    return {};
}

QString formatCount(std::optional<std::uint64_t> count)
{
    return count ? QString::number(static_cast<qulonglong>(*count)) : QStringLiteral("سرریز");
}

QString formatUtilization(double value)
{
    return QString::number(value, 'f', 6);
}

QString formatPercent(double value)
{
    return QString::number(value, 'f', 2) + QStringLiteral("%");
}

QTableWidget* makeResultTable(QWidget* parent, const QString& name,
                              const QStringList& columns, const QFont& font)
{
    auto* table = new QTableWidget(parent);
    table->setObjectName(name);
    table->setLayoutDirection(Qt::LeftToRight);
    table->setColumnCount(columns.size());
    table->setHorizontalHeaderLabels(columns);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setFont(font);
    table->verticalHeader()->hide();
    table->setAlternatingRowColors(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    return table;
}

void setResultRow(QTableWidget& table, int row, const QStringList& values)
{
    table.insertRow(row);
    for (int column = 0; column < values.size(); ++column) {
        auto* item = new QTableWidgetItem(values[column]);
        item->setTextAlignment(Qt::AlignCenter);
        table.setItem(row, column, item);
    }
}

QString chooseCsvFile(QWidget* parent, bool saving)
{
    QFileDialog dialog(parent);
    dialog.setOption(QFileDialog::DontUseNativeDialog);
    dialog.setWindowTitle(saving ? QStringLiteral("Save CSV") : QStringLiteral("Load CSV"));
    dialog.setAcceptMode(saving ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    dialog.setFileMode(saving ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
    dialog.setNameFilter(QStringLiteral("فایل CSV (*.csv)"));
    dialog.setDefaultSuffix(QStringLiteral("csv"));
    dialog.setLabelText(QFileDialog::LookIn, QStringLiteral("پوشه"));
    dialog.setLabelText(QFileDialog::FileName, QStringLiteral("نام فایل"));
    dialog.setLabelText(QFileDialog::FileType, QStringLiteral("نوع فایل"));
    dialog.setLabelText(QFileDialog::Accept, saving ? QStringLiteral("ذخیره") : QStringLiteral("باز کردن"));
    dialog.setLabelText(QFileDialog::Reject, QStringLiteral("لغو"));
    return dialog.exec() == QDialog::Accepted ? dialog.selectedFiles().value(0) : QString{};
}

} // namespace

MainWindow::MainWindow(const AppFonts& fonts)
{
    const auto title = QStringLiteral("تولید مجموعه تسک‌های دوره‌ای");
    setWindowTitle(QStringLiteral("Periodic Task Generator"));
    resize(1000, 680);

    auto* workspace = new QWidget;
    workspace->setObjectName(QStringLiteral("workspace"));
    workspace->setStyleSheet(QString::fromLatin1(windowStyleSheet));
    setCentralWidget(workspace);

    auto* main = new QVBoxLayout(workspace);
    main->setContentsMargins(20, 16, 20, 16);
    main->setSpacing(12);

    auto* heading = new QLabel(title);
    heading->setProperty("heading", true);
    QFont titleFont = fonts.bold;
    titleFont.setPointSize(17);
    heading->setFont(titleFont);
    main->addWidget(heading);

    phaseTabs_ = new QTabWidget;
    phaseTabs_->setObjectName(QStringLiteral("phaseTabs"));
    main->addWidget(phaseTabs_, 1);

    auto* taskPage = new QWidget;
    phaseTabs_->addTab(taskPage, QStringLiteral("تولید و مجموعهٔ تسک‌ها"));
    auto* columns = new QHBoxLayout(taskPage);
    columns->setSpacing(12);

    auto* sidePanel = new QWidget;
    sidePanel->setMinimumWidth(355);
    auto* side = new QVBoxLayout(sidePanel);
    side->setContentsMargins(0, 0, 0, 0);
    side->setSpacing(12);
    columns->addWidget(sidePanel);

    auto* config = makeCard(side, QStringLiteral("تنظیمات تولید"), fonts.bold);
    auto* form = new QFormLayout;
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(4);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    const Config configDefaults;
    const std::array<QString, InputCount> defaults{{
        QString::number(configDefaults.taskCount), QString::number(configDefaults.target, 'f', 2),
        QString::number(configDefaults.minPeriod), QString::number(configDefaults.maxPeriod),
        QString::number(configDefaults.seed), QString::number(configDefaults.maxAttempts)
    }};
    for (std::size_t i = 0; i < inputs_.size(); ++i) {
        auto* field = new QLineEdit(defaults[i]);
        field->setObjectName(QString::fromLatin1(inputFields[i].name));
        field->setLayoutDirection(Qt::LeftToRight);
        field->setAlignment(Qt::AlignRight);
        field->setMinimumWidth(85);
        field->setInputMethodHints(i == Target ? Qt::ImhFormattedNumbersOnly : Qt::ImhDigitsOnly);
        field->setAccessibleName(inputFields[i].label);
        inputs_[i] = field;
        form->addRow(inputFields[i].label, field);
    }
    config->addLayout(form);

    auto* actions = new QHBoxLayout;
    actions->setSpacing(6);
    generate_ = new QPushButton(QStringLiteral("تولید تسک‌ها"));
    generate_->setObjectName(QStringLiteral("generate"));
    generate_->setFont(fonts.bold);
    save_ = new QPushButton(QStringLiteral("ذخیره CSV"));
    save_->setObjectName(QStringLiteral("saveCsv"));
    save_->setEnabled(false);
    load_ = new QPushButton(QStringLiteral("بارگذاری CSV"));
    load_->setObjectName(QStringLiteral("loadCsv"));
    actions->addWidget(generate_);
    actions->addWidget(save_);
    actions->addWidget(load_);
    config->addLayout(actions);

    auto* results = makeCard(side, QStringLiteral("نتایج"), fonts.bold);
    auto* resultForm = new QFormLayout;
    resultForm->setHorizontalSpacing(10);
    resultForm->setVerticalSpacing(5);
    for (std::size_t i = 0; i < results_.size(); ++i) {
        auto* value = new QLabel(QStringLiteral("—"));
        value->setObjectName(QString::fromLatin1(resultFields[i].name));
        value->setFont(fonts.medium);
        value->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        results_[i] = value;
        resultForm->addRow(resultFields[i].label, value);
    }
    results->addLayout(resultForm);
    side->addStretch();

    auto* tableColumn = new QVBoxLayout;
    columns->addLayout(tableColumn, 1);
    auto* tasks = makeCard(tableColumn, QStringLiteral("جدول تسک‌ها"), fonts.bold, 1);

    table_ = new QTableWidget(0, 5);
    table_->setObjectName(QStringLiteral("taskTable"));
    table_->setAccessibleName(QStringLiteral("جدول تسک‌ها"));
    table_->setLayoutDirection(Qt::LeftToRight);
    table_->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Ci"),
                                       QStringLiteral("Ti"), QStringLiteral("Di"),
                                       QStringLiteral("Ui")});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->horizontalHeader()->setFont(fonts.medium);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(31);
    table_->setShowGrid(false);
    table_->setAlternatingRowColors(true);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tasks->addWidget(table_, 1);

    auto* resultPage = new QWidget;
    phaseTabs_->addTab(resultPage, QStringLiteral("شبیه‌سازی و گزارش‌ها"));
    auto* resultLayout = new QVBoxLayout(resultPage);
    resultLayout->setContentsMargins(12, 10, 12, 10);
    simulate_ = new QPushButton(QStringLiteral("اجرای زمان‌بندی EDF"));
    simulate_->setObjectName(QStringLiteral("runEdf"));
    simulate_->setFont(fonts.bold);
    simulate_->setEnabled(false);
    resultLayout->addWidget(simulate_);

    auto* statistics = new QFrame;
    statistics->setProperty("card", true);
    auto* statsGrid = new QGridLayout(statistics);
    const std::array<QString, StatCount> statNames{{
        QStringLiteral("الگوریتم"), QStringLiteral("ابر‌دوره"), QStringLiteral("کل کارها"),
        QStringLiteral("کارهای تکمیل‌شده"), QStringLiteral("کارهای ناتمام"),
        QStringLiteral("نقض مهلت"), QStringLiteral("تکمیل پس از مهلت"),
        QStringLiteral("پیش‌دستی"), QStringLiteral("زمان بیکاری"),
        QStringLiteral("نسبت بیکاری"), QStringLiteral("زمان مشغول"),
        QStringLiteral("بهره‌وری نظری"), QStringLiteral("بهره‌وری مشاهده‌شده"),
        QStringLiteral("تحلیل امکان‌پذیری")
    }};
    for (int i = 0; i < StatCount; ++i) {
        auto* label = new QLabel(QStringLiteral("—"));
        label->setObjectName(QStringLiteral("stat%1").arg(i));
        label->setFont(fonts.medium);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        stats_[i] = label;
        statsGrid->addWidget(new QLabel(statNames[i]), i / 3, (i % 3) * 2);
        statsGrid->addWidget(label, i / 3, (i % 3) * 2 + 1);
    }
    resultLayout->addWidget(statistics);

    resultTabs_ = new QTabWidget;
    resultTabs_->setObjectName(QStringLiteral("scheduleResultsTabs"));
    resultLayout->addWidget(resultTabs_, 1);
    auto* schedulePage = new QWidget;
    auto* scheduleLayout = new QVBoxLayout(schedulePage);
    scheduleTable_ = makeResultTable(schedulePage, QStringLiteral("scheduleTable"),
        {QStringLiteral("Start Time"), QStringLiteral("End Time"),
         QStringLiteral("Task ID"), QStringLiteral("Job ID"), QStringLiteral("Status")}, fonts.medium);
    scheduleLayout->addWidget(scheduleTable_);
    resultTabs_->addTab(schedulePage, QStringLiteral("جدول زمان‌بندی"));

    auto* jobPage = new QWidget;
    auto* jobLayout = new QVBoxLayout(jobPage);
    jobsTable_ = makeResultTable(jobPage, QStringLiteral("jobSummaryTable"),
        {QStringLiteral("Task ID"), QStringLiteral("Job ID"),
         QStringLiteral("Release Time"), QStringLiteral("Absolute Deadline"),
         QStringLiteral("Required Execution"), QStringLiteral("Completion Time"),
         QStringLiteral("Completion Status"), QStringLiteral("Deadline Miss")}, fonts.medium);
    jobLayout->addWidget(jobsTable_);
    resultTabs_->addTab(jobPage, QStringLiteral("خلاصهٔ کارها"));

    auto* idlePage = new QWidget;
    auto* idleLayout = new QVBoxLayout(idlePage);
    idleTable_ = makeResultTable(idlePage, QStringLiteral("idleTable"),
        {QStringLiteral("Start Time"), QStringLiteral("End Time"),
         QStringLiteral("Duration")}, fonts.medium);
    idleLayout->addWidget(idleTable_);
    resultTabs_->addTab(idlePage, QStringLiteral("بازه‌های بیکاری"));

    auto* chartPage = new QWidget;
    auto* chartLayout = new QVBoxLayout(chartPage);
    ganttScroll_ = new QScrollArea(chartPage);
    ganttScroll_->setObjectName(QStringLiteral("ganttScroll"));
    ganttScroll_->setLayoutDirection(Qt::LeftToRight);
    ganttScroll_->setWidgetResizable(false);
    ganttScroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    gantt_ = new GanttChart;
    ganttScroll_->setWidget(gantt_);
    chartLayout->addWidget(ganttScroll_);
    resultTabs_->addTab(chartPage, QStringLiteral("نمودار گانت"));
    ganttScroll_->setMinimumHeight(190);

    status_ = new QLabel(QStringLiteral("پارامترها را وارد کنید و «تولید تسک‌ها» را بزنید."));
    status_->setObjectName(QStringLiteral("status"));
    status_->setWordWrap(true);
    main->addWidget(status_);

    connect(generate_, &QPushButton::clicked, this, &MainWindow::generateTasks);
    connect(save_, &QPushButton::clicked, this, &MainWindow::saveTaskSet);
    connect(load_, &QPushButton::clicked, this, &MainWindow::loadTaskSet);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &MainWindow::showSelectedJobs);
    connect(simulate_, &QPushButton::clicked, this, &MainWindow::runSimulation);
}

std::optional<Config> MainWindow::readConfig(QString& error) const
{
    const QLocale persian(QLocale::Persian, QLocale::Iran);
    const auto integer = [this, &persian](Input field, int& value) {
        const QString text = inputs_[field]->text().trimmed();
        bool ok = false;
        value = text.toInt(&ok);
        if (!ok) {
            value = persian.toInt(text, &ok);
        }
        return ok;
    };

    Config config;
    if (!integer(TaskCount, config.taskCount)) {
        error = configErrorText(ConfigError::TaskCount);
        return std::nullopt;
    }

    bool ok = false;
    const QString target = inputs_[Target]->text().trimmed();
    config.target = target.toDouble(&ok);
    if (!ok) {
        config.target = persian.toDouble(target, &ok);
    }
    if (!ok) {
        error = configErrorText(ConfigError::Target);
        return std::nullopt;
    }

    if (!integer(MinPeriod, config.minPeriod) || !integer(MaxPeriod, config.maxPeriod)) {
        error = configErrorText(ConfigError::Periods);
        return std::nullopt;
    }

    const QString seedText = inputs_[Seed]->text().trimmed();
    auto seed = seedText.toULongLong(&ok);
    if (!ok) {
        seed = persian.toULongLong(seedText, &ok);
    }
    if (!ok || seed > std::numeric_limits<std::uint32_t>::max()) {
        error = QStringLiteral("بذر تصادفی باید عددی صحیح بین ۰ و ۴۲۹۴۹۶۷۲۹۵ باشد.");
        return std::nullopt;
    }
    config.seed = static_cast<std::uint32_t>(seed);

    if (!integer(MaxAttempts, config.maxAttempts)) {
        error = configErrorText(ConfigError::Attempts);
        return std::nullopt;
    }

    error = configErrorText(validateConfig(config));
    if (!error.isEmpty()) {
        return std::nullopt;
    }
    return config;
}

void MainWindow::generateTasks()
{
    QString error;
    const auto config = readConfig(error);
    if (!config) {
        showStatus(error, true);
        return;
    }

    GenerationResult result;
    try {
        result = phase1::generateTasks(*config);
    } catch (const std::bad_alloc&) {
        showStatus(QStringLiteral("حافظهٔ کافی برای تعداد تسک‌های واردشده وجود ندارد."), true);
        return;
    }

    if (result.tasks.empty()) {
        showStatus(QStringLiteral(
            "در %1 تلاش، مجموعه‌ای در فاصلهٔ ۰٫۰۲ از بهره‌وری هدف پیدا نشد. "
            "بازهٔ دوره یا بهره‌وری هدف را بررسی کنید.").arg(result.attempts), true);
        return;
    }

    showTaskSet({*config, std::move(result.tasks), result.attempts});
    showStatus(QStringLiteral("%1 تسک دوره‌ای تولید شد.").arg(config->taskCount));
}

void MainWindow::saveTaskSet()
{
    const auto path = chooseCsvFile(this, true);
    if (path.isEmpty()) {
        return;
    }

    QString error;
    if (!saveCsv(path, displayed_, error)) {
        showStatus(QStringLiteral("ذخیرهٔ CSV انجام نشد. %1").arg(error), true);
        return;
    }
    showStatus(QStringLiteral("مجموعهٔ تسک‌ها در فایل CSV ذخیره شد."));
}

void MainWindow::loadTaskSet()
{
    const auto path = chooseCsvFile(this, false);
    if (path.isEmpty()) {
        return;
    }

    CsvData data;
    QString error;
    if (!loadCsv(path, data, error)) {
        showStatus(QStringLiteral("بارگذاری CSV انجام نشد. %1").arg(error), true);
        return;
    }

    const Config config = data.config;
    inputs_[TaskCount]->setText(QString::number(config.taskCount));
    inputs_[Target]->setText(QLocale::c().toString(config.target, 'g', QLocale::FloatingPointShortest));
    inputs_[MinPeriod]->setText(QString::number(config.minPeriod));
    inputs_[MaxPeriod]->setText(QString::number(config.maxPeriod));
    inputs_[Seed]->setText(QString::number(config.seed));
    inputs_[MaxAttempts]->setText(QString::number(config.maxAttempts));
    showTaskSet(std::move(data));
    showStatus(QStringLiteral("%1 تسک دوره‌ای از فایل CSV بارگذاری شد.").arg(config.taskCount));
}

void MainWindow::showTaskSet(CsvData data)
{
    metrics_ = calculateMetrics(data.tasks, data.config.target);
    displayed_ = std::move(data);
    schedule_.reset();
    gantt_->setSchedule(nullptr);
    scheduleTable_->setRowCount(0);
    jobsTable_->setRowCount(0);
    idleTable_->setRowCount(0);
    for (auto* value : stats_) value->setText(QStringLiteral("—"));
    simulate_->setEnabled(!displayed_.tasks.empty());
    save_->setEnabled(true);

    {
        const QSignalBlocker blockSelection(table_);
        table_->clearContents();
        table_->setRowCount(static_cast<int>(displayed_.tasks.size()));
        for (int row = 0; row < table_->rowCount(); ++row) {
            const auto& task = displayed_.tasks[static_cast<std::size_t>(row)];
            const std::array<QString, 5> values{{
                QString::number(task.id), QString::number(task.execution), QString::number(task.period),
                QString::number(task.deadline), formatUtilization(task.utilization())
            }};
            for (int column = 0; column < table_->columnCount(); ++column) {
                auto* item = new QTableWidgetItem(values[static_cast<std::size_t>(column)]);
                item->setTextAlignment(Qt::AlignCenter);
                table_->setItem(row, column, item);
            }
        }
        table_->selectRow(0);
    }

    results_[TargetValue]->setText(formatUtilization(displayed_.config.target));
    results_[ActualValue]->setText(formatUtilization(metrics_.utilization));
    results_[DifferenceValue]->setText(formatUtilization(metrics_.difference));
    results_[HyperperiodValue]->setText(formatCount(metrics_.hyperperiod));
    results_[TotalJobsValue]->setText(formatCount(metrics_.totalJobs));
    results_[AttemptsValue]->setText(QString::number(displayed_.attempts));
    showSelectedJobs();
}

void MainWindow::runSimulation()
{
    phase2::SimulationPlan plan;
    try {
        plan = phase2::planSimulation(displayed_.tasks);
    } catch (const std::bad_alloc&) {
        showStatus(QStringLiteral("برای پیش‌بررسی مجموعهٔ تسک‌ها حافظهٔ کافی وجود ندارد؛ شبیه‌سازی آغاز نشد."), true);
        return;
    }
    if (!plan.allowed()) {
        const QString hyperperiod = plan.metrics.hyperperiod
            ? QString::number(static_cast<qulonglong>(*plan.metrics.hyperperiod))
            : QStringLiteral("سرریز");
        const QString jobs = plan.metrics.totalJobs
            ? QString::number(static_cast<qulonglong>(*plan.metrics.totalJobs))
            : QStringLiteral("سرریز");
        const QString estimate = plan.estimatedBytes
            ? QStringLiteral("%1 MiB").arg(static_cast<double>(*plan.estimatedBytes) / (1024.0 * 1024.0), 0, 'f', 2)
            : QStringLiteral("قابل محاسبه نیست");
        QString reason;
        if (plan.error == phase2::PlanError::ResourceLimit) {
            reason = QStringLiteral("مجموعه از حد مجاز شبیه‌سازی (۲۰٬۰۰۰ کار یا ۱۲۸ MiB برآورد حافظه) بیشتر است. هیچ کاری تولید یا حذف نشد؛ پارامترهای تسک تغییر نکردند.");
        } else if (plan.error == phase2::PlanError::HyperperiodOverflow
                   || plan.error == phase2::PlanError::JobCountOverflow) {
            reason = QStringLiteral("ابر‌دوره یا تعداد کارها از محدودهٔ محاسبات ۶۴ بیتی بیشتر است؛ شبیه‌سازی شروع نشد.");
        } else if (plan.error == phase2::PlanError::MemoryOverflow) {
            reason = QStringLiteral("برآورد حافظه از محدودهٔ محاسبات ۶۴ بیتی بیشتر است؛ شبیه‌سازی شروع نشد.");
        } else {
            reason = QStringLiteral("مجموعهٔ تسک برای مدل پایه EDF معتبر نیست.");
        }
        showStatus(QStringLiteral("ابر‌دوره: %1 تیک؛ تعداد دقیق کارها: %2؛ حافظهٔ برآوردشده: %3. %4")
                       .arg(hyperperiod, jobs, estimate, reason), true);
        return;
    }
    try {
        showSchedule(phase2::simulateEdf(displayed_.tasks));
    } catch (const std::bad_alloc&) {
        schedule_.reset();
        gantt_->setSchedule(nullptr);
        scheduleTable_->setRowCount(0);
        jobsTable_->setRowCount(0);
        idleTable_->setRowCount(0);
        for (auto* value : stats_) value->setText(QStringLiteral("—"));
        showStatus(QStringLiteral("سیستم نتوانست حافظهٔ برآوردشده را تخصیص دهد؛ هیچ نتیجهٔ ناقصی نمایش داده نشد."), true);
    } catch (const std::exception&) {
        schedule_.reset();
        gantt_->setSchedule(nullptr);
        scheduleTable_->setRowCount(0);
        jobsTable_->setRowCount(0);
        idleTable_->setRowCount(0);
        for (auto* value : stats_) value->setText(QStringLiteral("—"));
        showStatus(QStringLiteral("شبیه‌سازی برای این مجموعهٔ تسک انجام نشد."), true);
    }
}

void MainWindow::showSchedule(phase2::Schedule schedule)
{
    schedule_ = std::move(schedule);
    const auto& result = *schedule_;
    gantt_->setSchedule(&result);
    phaseTabs_->setCurrentIndex(1);
    resultTabs_->setCurrentIndex(3);
    ganttScroll_->horizontalScrollBar()->setValue(0);
    const auto putStat = [this](Stat stat, const QString& value) { stats_[stat]->setText(value); };
    putStat(AlgorithmStat, QStringLiteral("Preemptive EDF"));
    putStat(HyperperiodStat, QString::number(static_cast<qulonglong>(result.hyperperiod)));
    putStat(JobsStat, QString::number(static_cast<qulonglong>(result.jobs.size())));
    putStat(CompletedStat, QString::number(static_cast<qulonglong>(result.completedJobs)));
    putStat(IncompleteStat, QString::number(static_cast<qulonglong>(result.incompleteJobs)));
    putStat(MissesStat, QString::number(static_cast<qulonglong>(result.deadlineMisses)));
    putStat(LateStat, QString::number(static_cast<qulonglong>(result.lateCompletedJobs)));
    putStat(PreemptionsStat, QString::number(static_cast<qulonglong>(result.preemptions)));
    putStat(IdleStat, QStringLiteral("%1 تیک").arg(static_cast<qulonglong>(result.totalIdle)));
    putStat(IdleRatioStat, formatPercent(result.idleRatio));
    putStat(BusyStat, QStringLiteral("%1 تیک").arg(static_cast<qulonglong>(result.busyTime)));
    putStat(TheoreticalStat, formatPercent(result.theoreticalUtilization));
    putStat(ObservedStat, formatPercent(result.observedUtilization));
    const bool utilizationMatches = std::abs(result.theoreticalUtilization - result.observedUtilization) < 1e-9;
    QString analysis = result.utilizationTestApplicable
        ? QStringLiteral("آزمون EDF: %1؛ شبیه‌سازی: %2%3")
              .arg(result.theoreticallySchedulable ? QStringLiteral("قابل زمان‌بندی")
                                                  : QStringLiteral("غیرقابل زمان‌بندی"),
                   result.deadlineMisses == 0 ? QStringLiteral("بدون نقض مهلت")
                                              : QStringLiteral("دارای نقض مهلت"),
                   result.deadlineMisses == 0 && !utilizationMatches
                       ? QStringLiteral("؛ اختلاف بهره‌وری نیازمند بررسی است") : QString{})
        : QStringLiteral("آزمون سادهٔ بهره‌وری برای این مجموعه معتبر نیست.");
    if (result.theoreticallySchedulable && result.deadlineMisses != 0) {
        analysis += QStringLiteral("؛ نتیجه با آزمون EDF سازگار نیست و پیاده‌سازی باید بررسی شود.");
    }
    putStat(AnalysisStat, analysis);

    scheduleTable_->setRowCount(0);
    for (const auto& segment : result.segments) {
        if (!segment.job) {
            setResultRow(*scheduleTable_, scheduleTable_->rowCount(),
                         {QString::number(static_cast<qulonglong>(segment.start)),
                          QString::number(static_cast<qulonglong>(segment.end)),
                          QStringLiteral("—"), QStringLiteral("—"), QStringLiteral("بیکاری")});
            continue;
        }
        const auto index = *segment.job;
        const auto& job = result.jobs[index];
        const auto status = result.preemptedJobs[index]
            ? QStringLiteral("تکهٔ پیش‌دستی‌شده") : QStringLiteral("اجرا");
        setResultRow(*scheduleTable_, scheduleTable_->rowCount(),
                     {QString::number(static_cast<qulonglong>(segment.start)),
                      QString::number(static_cast<qulonglong>(segment.end)),
                      QStringLiteral("T%1").arg(job.taskId),
                      QString::fromStdString(job.id()), status});
    }

    jobsTable_->setRowCount(0);
    for (const auto& job : result.jobs) {
        setResultRow(*jobsTable_, jobsTable_->rowCount(),
                     {QStringLiteral("T%1").arg(job.taskId), QString::fromStdString(job.id()),
                      QString::number(static_cast<qulonglong>(job.release)),
                      QString::number(static_cast<qulonglong>(job.deadline)),
                      QString::number(static_cast<qulonglong>(job.required)),
                      job.completion ? QString::number(static_cast<qulonglong>(*job.completion))
                                     : QStringLiteral("—"),
                      job.completed() ? QStringLiteral("تکمیل‌شده") : QStringLiteral("ناتمام"),
                      job.deadlineMiss ? QStringLiteral("بله") : QStringLiteral("خیر")});
    }

    idleTable_->setRowCount(0);
    for (const auto& interval : result.idle) {
        setResultRow(*idleTable_, idleTable_->rowCount(),
                     {QString::number(static_cast<qulonglong>(interval.start)),
                      QString::number(static_cast<qulonglong>(interval.end)),
                      QString::number(static_cast<qulonglong>(interval.duration()))});
    }
    showStatus(QStringLiteral("شبیه‌سازی EDF کامل شد؛ %1 نقض مهلت ثبت شد.")
                   .arg(static_cast<qulonglong>(result.deadlineMisses)), result.deadlineMisses != 0);
}

void MainWindow::showSelectedJobs()
{
    const auto selection = table_->selectionModel()->selectedRows();
    if (selection.isEmpty()) {
        results_[SelectedJobsValue]->setText(QStringLiteral("—"));
        return;
    }

    const auto row = static_cast<std::size_t>(selection.first().row());
    const auto jobs = row < metrics_.jobs.size()
        ? std::optional<std::uint64_t>{metrics_.jobs[row]} : std::nullopt;
    results_[SelectedJobsValue]->setText(formatCount(jobs));
}

void MainWindow::showStatus(const QString& message, bool error)
{
    status_->setProperty("error", error);
    status_->setText(message);
    status_->style()->unpolish(status_);
    status_->style()->polish(status_);
}

} // namespace phase1
