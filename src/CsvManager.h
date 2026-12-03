#pragma once

#include "Task.h"

#include <QString>

#include <vector>

namespace phase1 {

struct CsvData {
    Config config;
    std::vector<Task> tasks;
    int attempts = 0;
};

bool saveCsv(const QString& path, const CsvData& data, QString& error);
bool loadCsv(const QString& path, CsvData& data, QString& error);

} // namespace phase1
