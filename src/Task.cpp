#include "Task.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace phase1 {

double Task::utilization() const
{
    return static_cast<double>(execution) / period;
}

ConfigError validateConfig(const Config& config)
{
    if (config.taskCount < 10) {
        return ConfigError::TaskCount;
    }
    if (!std::isfinite(config.target) || config.target <= 0.0 || config.target > 1.0) {
        return ConfigError::Target;
    }
    if (config.minPeriod <= 0 || config.minPeriod > config.maxPeriod) {
        return ConfigError::Periods;
    }
    if (config.maxAttempts <= 0) {
        return ConfigError::Attempts;
    }

    const double lowestUtilization = static_cast<double>(config.taskCount) / config.maxPeriod;
    const double highestAllowed = std::min(1.0, config.target + utilizationTolerance);
    if (lowestUtilization - highestAllowed > 8 * std::numeric_limits<double>::epsilon()) {
        return ConfigError::Unreachable;
    }
    return ConfigError::None;
}

bool isValidTask(const Task& task, const Config& config)
{
    return task.id > 0 && task.execution > 0 && task.execution <= task.period
        && task.period > 0 && task.period >= config.minPeriod && task.period <= config.maxPeriod
        && task.deadline == task.period && task.offset == 0;
}

} // namespace phase1
