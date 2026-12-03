#include "CsvManager.h"

#include <QFile>
#include <QLocale>
#include <QSaveFile>
#include <QStringConverter>
#include <QStringList>
#include <QTextStream>

#include <cmath>
#include <limits>
#include <unordered_set>
#include <utility>

namespace phase1 {
namespace {

const QString csvHeader = QStringLiteral(
    "ID,Ci,Ti,Di,Oi,Ui,TaskCount,TargetUtilization,MinPeriod,MaxPeriod,"
    "RandomSeed,MaxAttempts,GenerationAttempts");

enum Column {
    Id, Execution, Period, Deadline, Offset, Utilization,
    TaskCount, Target, MinPeriod, MaxPeriod, Seed, MaxAttempts, Attempts,
    ColumnCount
};

bool readInt(const QString& field, int& value)
{
    bool ok = false;
    value = field.toInt(&ok);
    return ok;
}

bool readDouble(const QString& field, double& value)
{
    bool ok = false;
    value = field.toDouble(&ok);
    return ok && std::isfinite(value);
}

bool readSeed(const QString& field, std::uint32_t& seed)
{
    bool ok = false;
    const auto value = field.toULongLong(&ok);
    if (!ok || value > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    seed = static_cast<std::uint32_t>(value);
    return true;
}

bool parseRow(const QStringList& fields, Task& task, Config& config, int& attempts)
{
    // The value in the Ui column is informational. Task::utilization() uses Ci/Ti.
    double storedUtilization = 0;
    return fields.size() == ColumnCount
        && readInt(fields[Id], task.id)
        && readInt(fields[Execution], task.execution)
        && readInt(fields[Period], task.period)
        && readInt(fields[Deadline], task.deadline)
        && readInt(fields[Offset], task.offset)
        && readDouble(fields[Utilization], storedUtilization)
        && readInt(fields[TaskCount], config.taskCount)
        && readDouble(fields[Target], config.target)
        && readInt(fields[MinPeriod], config.minPeriod)
        && readInt(fields[MaxPeriod], config.maxPeriod)
        && readSeed(fields[Seed], config.seed)
        && readInt(fields[MaxAttempts], config.maxAttempts)
        && readInt(fields[Attempts], attempts);
}

bool sameConfig(const Config& first, const Config& second)
{
    return first.taskCount == second.taskCount && first.target == second.target
        && first.minPeriod == second.minPeriod && first.maxPeriod == second.maxPeriod
        && first.seed == second.seed && first.maxAttempts == second.maxAttempts;
}

bool validMetadata(const Config& config, int attempts)
{
    return validateConfig(config) == ConfigError::None
        && attempts >= 1 && attempts <= config.maxAttempts;
}

} // namespace

bool saveCsv(const QString& path, const CsvData& data, QString& error)
{
    const Config& config = data.config;
    if (!validMetadata(config, data.attempts)
        || data.tasks.size() != static_cast<std::size_t>(config.taskCount)) {
        error = QStringLiteral("تنظیمات مجموعهٔ تسک‌ها برای ذخیره معتبر نیست.");
        return false;
    }
    std::unordered_set<int> ids;
    for (const Task& task : data.tasks) {
        if (!isValidTask(task, config) || !ids.insert(task.id).second) {
            error = QStringLiteral("مجموعهٔ تسک‌ها شامل تسک نامعتبر یا شناسهٔ تکراری است.");
            return false;
        }
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = QStringLiteral("فایل مقصد برای نوشتن باز نشد.");
        return false;
    }

    QTextStream output(&file);
    output.setEncoding(QStringConverter::Utf8);
    output.setLocale(QLocale::c());
    output.setRealNumberPrecision(std::numeric_limits<double>::max_digits10);
    output << csvHeader << '\n';
    for (const Task& task : data.tasks) {
        output << task.id << ',' << task.execution << ',' << task.period << ','
               << task.deadline << ',' << task.offset << ',' << task.utilization() << ','
               << config.taskCount << ',' << config.target << ',' << config.minPeriod << ','
               << config.maxPeriod << ',' << config.seed << ',' << config.maxAttempts << ','
               << data.attempts << '\n';
    }
    output.flush();
    if (output.status() != QTextStream::Ok || !file.commit()) {
        error = QStringLiteral("نوشتن فایل کامل نشد.");
        return false;
    }

    error.clear();
    return true;
}

bool loadCsv(const QString& path, CsvData& data, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        error = QStringLiteral("فایل برای خواندن باز نشد.");
        return false;
    }

    QTextStream input(&file);
    input.setEncoding(QStringConverter::Utf8);
    if (input.readLine().trimmed() != csvHeader) {
        error = QStringLiteral("سرستون‌های فایل با قالب مورد انتظار مطابقت ندارند.");
        return false;
    }

    CsvData loaded;
    std::unordered_set<int> ids;
    for (qsizetype lineNumber = 2; !input.atEnd(); ++lineNumber) {
        const QString line = input.readLine();
        if (line.trimmed().isEmpty()) {
            continue;
        }

        Task task{};
        Config config;
        int attempts = 0;
        if (!parseRow(line.split(u','), task, config, attempts)) {
            error = QStringLiteral("قالب یا مقدار عددی در سطر %1 معتبر نیست.").arg(lineNumber);
            return false;
        }
        if (loaded.tasks.empty()) {
            if (!validMetadata(config, attempts)) {
                error = QStringLiteral("تنظیمات یا تعداد تلاش‌ها در فایل معتبر نیست.");
                return false;
            }
            loaded.config = config;
            loaded.attempts = attempts;
        } else if (!sameConfig(loaded.config, config) || loaded.attempts != attempts) {
            error = QStringLiteral("تنظیمات سطر %1 با سطر اول داده‌ها یکسان نیست.").arg(lineNumber);
            return false;
        }
        if (!isValidTask(task, config) || !ids.insert(task.id).second) {
            error = QStringLiteral("تسک سطر %1 نامعتبر است یا شناسهٔ تکراری دارد.").arg(lineNumber);
            return false;
        }
        if (loaded.tasks.size() >= static_cast<std::size_t>(loaded.config.taskCount)) {
            error = QStringLiteral("تعداد تسک‌های فایل با مقدار ثبت‌شده مطابقت ندارد.");
            return false;
        }
        loaded.tasks.push_back(task);
    }
    if (input.status() != QTextStream::Ok || file.error() != QFileDevice::NoError) {
        error = QStringLiteral("خواندن فایل کامل نشد.");
        return false;
    }
    if (loaded.tasks.size() != static_cast<std::size_t>(loaded.config.taskCount)) {
        error = QStringLiteral("تعداد تسک‌های فایل با مقدار ثبت‌شده مطابقت ندارد.");
        return false;
    }

    data = std::move(loaded);
    error.clear();
    return true;
}

} // namespace phase1
