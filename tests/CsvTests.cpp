#include "CsvManager.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

using phase1::CsvData;
using phase1::loadCsv;
using phase1::saveCsv;

enum Column { Id = 0, Deadline = 3, Utilization = 5, Seed = 10, Attempts = 12 };

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Open CSV fixture for reading");
    return file.readAll();
}

void writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    require(file.open(QIODevice::WriteOnly), "Open CSV fixture for writing");
    require(file.write(bytes) == bytes.size(), "Write CSV fixture");
}

CsvData exampleData()
{
    CsvData data;
    data.config.target = 0.803000000000003;
    data.config.seed = std::numeric_limits<std::uint32_t>::max();
    data.attempts = data.config.maxAttempts;
    for (int id = 1; id <= data.config.taskCount; ++id) {
        const int period = 20 + 3 * id;
        data.tasks.push_back({id, 1 + id % 3, period, period, 0});
    }
    return data;
}

void requireSameData(const CsvData& actual, const CsvData& expected)
{
    require(actual.config.taskCount == expected.config.taskCount, "Preserve configured task count");
    require(actual.config.target == expected.config.target, "Preserve exact target utilization");
    require(actual.config.minPeriod == expected.config.minPeriod, "Preserve minimum period");
    require(actual.config.maxPeriod == expected.config.maxPeriod, "Preserve maximum period");
    require(actual.config.seed == expected.config.seed, "Preserve full unsigned seed");
    require(actual.config.maxAttempts == expected.config.maxAttempts, "Preserve maximum attempts");
    require(actual.attempts == expected.attempts, "Preserve generation attempts");
    require(actual.tasks.size() == expected.tasks.size(), "Preserve task count");
    for (std::size_t index = 0; index < actual.tasks.size(); ++index) {
        const auto& task = actual.tasks[index];
        const auto& expectedTask = expected.tasks[index];
        require(task.id == expectedTask.id && task.execution == expectedTask.execution
                    && task.period == expectedTask.period && task.deadline == expectedTask.deadline
                    && task.offset == expectedTask.offset,
                "Preserve task order and parameters");
    }
}

QByteArray withField(const QByteArray& csv, int row, Column column, const QByteArray& value)
{
    auto rows = csv.split('\n');
    auto fields = rows[row].split(',');
    fields[column] = value;
    rows[row] = fields.join(',');
    return rows.join('\n');
}

void testCsv(const QTemporaryDir& directory)
{
    const QString path = directory.filePath(QStringLiteral("\u062A\u0633\u06A9.csv"));
    CsvData original = exampleData();
    QString error;
    require(saveCsv(path, original, error), "Save tasks to a Unicode path");
    const QByteArray exported = readFile(path);
    require(exported.startsWith("ID,Ci,Ti,Di,Oi,Ui,TaskCount,TargetUtilization,MinPeriod,"
                                "MaxPeriod,RandomSeed,MaxAttempts,GenerationAttempts\n"),
            "Write the documented CSV header");

    CsvData loaded;
    require(loadCsv(path, loaded, error), "Load the exported task set with its original target");
    requireSameData(loaded, original);

    QByteArray modified = withField(exported, 1, Utilization, "0.99");
    modified.replace("\n", "\r\n");
    writeFile(path, QByteArray("\xEF\xBB\xBF") + modified);
    require(loadCsv(path, loaded, error), "Import CSV with UTF-8 BOM, CRLF, and a modified Ui");
    requireSameData(loaded, original);
    require(std::abs(loaded.tasks.front().utilization() - 2.0 / 23.0) < 1e-12,
            "Recalculate Ui from Ci and Ti");

    const auto reject = [&](const QByteArray& invalid, const char* message) {
        writeFile(path, invalid);
        require(!loadCsv(path, loaded, error) && !error.isEmpty(), message);
        requireSameData(loaded, original);
    };
    reject("invalid header\n", "Reject a malformed header");
    reject(withField(exported, 1, Deadline, "22"), "Reject a deadline that differs from its period");
    reject(withField(exported, 2, Id, "1"), "Reject a duplicate ID");
    reject(withField(exported, 2, Seed, "42"), "Reject inconsistent metadata");
    reject(withField(exported, 1, Seed, "4294967296"), "Reject a seed that exceeds 32 bits");
    reject(withField(exported, 1, Attempts, "10001"), "Reject attempts above the configured limit");
    reject(withField(exported, 1, Utilization, "nan"), "Reject a malformed numeric field");
    auto shortRows = exported.split('\n');
    shortRows.removeAt(1);
    reject(shortRows.join('\n'), "Reject a task count that disagrees with the metadata");

    require(!saveCsv(directory.filePath(QStringLiteral("missing/tasks.csv")), original, error)
                && !error.isEmpty(),
            "Report failure to open an invalid export path");
    writeFile(path, exported);
    original.tasks[1].id = original.tasks[0].id;
    require(!saveCsv(path, original, error) && !error.isEmpty(), "Reject invalid data on export");
    require(readFile(path) == exported, "Preserve the previous file after an export failure");
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    try {
        QTemporaryDir directory;
        require(directory.isValid(), "Create a temporary CSV fixture directory");
        testCsv(directory);
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 1;
    }
    return 0;
}
