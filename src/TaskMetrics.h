#pragma once

#include "Task.h"

#include <optional>
#include <vector>

namespace phase1 {

struct Metrics {
    double utilization = 0.0;
    double difference = 0.0;
    std::optional<std::uint64_t> hyperperiod;
    std::optional<std::uint64_t> totalJobs;
    std::vector<std::uint64_t> jobs;
};

Metrics calculateMetrics(const std::vector<Task>& tasks, double target);

} // namespace phase1
