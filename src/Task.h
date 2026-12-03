#pragma once

#include <cstdint>

namespace phase1 {

inline constexpr double utilizationTolerance = 0.02;

struct Task {
    int id;
    int execution;
    int period;
    int deadline;
    int offset;

    double utilization() const;
};

struct Config {
    int taskCount = 10;
    double target = 0.60;
    int minPeriod = 20;
    int maxPeriod = 100;
    std::uint32_t seed = 12345;
    int maxAttempts = 10000;
};

enum class ConfigError { None, TaskCount, Target, Periods, Attempts, Unreachable };

ConfigError validateConfig(const Config& config);
bool isValidTask(const Task& task, const Config& config);

} // namespace phase1
