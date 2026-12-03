#include "TaskMetrics.h"

#include <cmath>
#include <limits>
#include <numeric>

namespace phase1 {

Metrics calculateMetrics(const std::vector<Task>& tasks, double target)
{
    Metrics metrics;
    if (tasks.empty()) {
        return metrics;
    }

    long double total = 0.0L;
    for (const auto& task : tasks) {
        if (task.period <= 0) {
            return {};
        }
        total += static_cast<long double>(task.execution) / task.period;
    }
    metrics.utilization = static_cast<double>(total);
    metrics.difference = std::abs(metrics.utilization - target);

    constexpr auto maxValue = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t hyperperiod = 1;
    for (const auto& task : tasks) {
        const auto period = static_cast<std::uint64_t>(task.period);
        const auto reduced = hyperperiod / std::gcd(hyperperiod, period);
        if (reduced > maxValue / period) {
            return metrics;
        }
        hyperperiod = reduced * period;
    }
    metrics.hyperperiod = hyperperiod;

    metrics.jobs.reserve(tasks.size());
    metrics.totalJobs = 0;
    for (const auto& task : tasks) {
        const auto count = hyperperiod / static_cast<std::uint64_t>(task.period);
        metrics.jobs.push_back(count);
        if (metrics.totalJobs) {
            if (count > maxValue - *metrics.totalJobs) {
                metrics.totalJobs.reset();
            } else {
                *metrics.totalJobs += count;
            }
        }
    }
    return metrics;
}

} // namespace phase1
