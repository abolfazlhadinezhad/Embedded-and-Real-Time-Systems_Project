#include "TaskGenerator.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <utility>

namespace phase1 {
namespace {

constexpr double comparisonSlack = 8 * std::numeric_limits<double>::epsilon();

int randomPeriod(std::mt19937& random, int minimum, int maximum)
{
    const auto periodCount = static_cast<std::uint64_t>(maximum - minimum) + 1;
    constexpr auto randomCount = static_cast<std::uint64_t>(std::mt19937::max()) + 1;
    const auto cutoff = randomCount - randomCount % periodCount;

    // Reject the incomplete final range to keep every period equally likely.
    auto sample = random();
    while (sample >= cutoff) {
        sample = random();
    }
    return minimum + static_cast<int>(sample % periodCount);
}

bool adjustExecutionTimes(std::vector<Task>& tasks, double total, double target)
{
    if (total - target > utilizationTolerance + comparisonSlack || total > 1.0 + comparisonSlack) {
        return false;
    }

    // Give each task an equal share of the remaining utilization, rounded down to ticks.
    const double share = std::max(0.0, target - total) / static_cast<double>(tasks.size());
    for (auto& task : tasks) {
        const auto ticks = static_cast<int>(share * task.period);
        task.execution += ticks;
        total += static_cast<double>(ticks) / task.period;
    }

    // The longest period gives the finest utilization step for the remaining adjustment.
    auto& longest = *std::max_element(tasks.begin(), tasks.end(), [](const Task& left, const Task& right) {
        return left.period < right.period;
    });
    const double remainingTicks = std::max(0.0, target - total) * longest.period;
    auto extra = static_cast<int>(std::round(remainingTicks));
    if (total + static_cast<double>(extra) / longest.period > 1.0 + comparisonSlack) {
        extra = static_cast<int>(remainingTicks);
    }
    longest.execution += extra;
    total += static_cast<double>(extra) / longest.period;

    return std::abs(total - target) <= utilizationTolerance + comparisonSlack;
}

} // namespace

GenerationResult generateTasks(const Config& config)
{
    if (validateConfig(config) != ConfigError::None) {
        return {};
    }

    std::mt19937 random(config.seed);
    std::vector<Task> tasks;
    tasks.reserve(static_cast<std::size_t>(config.taskCount));
    for (int attempt = 0; attempt < config.maxAttempts; ++attempt) {
        tasks.clear();
        double total = 0.0;
        for (int index = 0; index < config.taskCount; ++index) {
            const int period = randomPeriod(random, config.minPeriod, config.maxPeriod);
            tasks.push_back({index + 1, 1, period, period, 0});
            total += tasks.back().utilization();
        }
        if (adjustExecutionTimes(tasks, total, config.target)) {
            return {std::move(tasks), attempt + 1};
        }
    }
    return {{}, config.maxAttempts};
}

} // namespace phase1
