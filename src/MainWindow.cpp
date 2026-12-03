#include "MainWindow.h"

#include "AppFonts.h"
#include "Task.h"

#include <QAbstractItemView>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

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

    auto* columns = new QHBoxLayout;
    columns->setSpacing(12);
    main->addLayout(columns, 1);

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
    const std::array<QString, 6> defaults{{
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
        field->setInputMethodHints(i == 1 ? Qt::ImhFormattedNumbersOnly : Qt::ImhDigitsOnly);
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
    generate_->setEnabled(false);
    save_ = new QPushButton(QStringLiteral("ذخیره CSV"));
    save_->setObjectName(QStringLiteral("saveCsv"));
    save_->setEnabled(false);
    load_ = new QPushButton(QStringLiteral("بارگذاری CSV"));
    load_->setObjectName(QStringLiteral("loadCsv"));
    load_->setEnabled(false);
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

    status_ = new QLabel(QStringLiteral("پارامترها را وارد کنید."));
    status_->setObjectName(QStringLiteral("status"));
    status_->setWordWrap(true);
    main->addWidget(status_);
}

} // namespace phase1
