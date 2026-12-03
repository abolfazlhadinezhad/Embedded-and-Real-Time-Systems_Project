#include "Task.h"
#include "TaskGenerator.h"
#include "TaskMetrics.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

namespace {

using namespace phase1;

void check(bool condition, std::string_view message)
{
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void checkClose(double actual, double expected, std::string_view message)
{
    check(std::abs(actual - expected) < 1e-12, message);
}

void testValidation()
{
    Config config;
    check(validateConfig(config) == ConfigError::None, "Default configuration should be valid");

    config.taskCount = 9;
    check(validateConfig(config) == ConfigError::TaskCount, "Minimum task count is ten");
    config = {};
    config.minPeriod = 0;
    check(validateConfig(config) == ConfigError::Periods, "A zero period is invalid");
    config.minPeriod = config.maxPeriod + 1;
    check(validateConfig(config) == ConfigError::Periods, "An inverted period range is invalid");
    config = {};
    config.target = std::numeric_limits<double>::quiet_NaN();
    check(validateConfig(config) == ConfigError::Target, "Target utilization must be finite");
    config.target = 1.01;
    check(validateConfig(config) == ConfigError::Target, "Target cannot exceed single-core capacity");
    config.target = 0.05;
    check(validateConfig(config) == ConfigError::Unreachable, "Minimum utilization exceeds tolerance");
    config = {};
    config.maxAttempts = 0;
    check(validateConfig(config) == ConfigError::Attempts, "Attempt limit must be positive");

    config = {};
    const Task task{1, 3, 25, 25, 0};
    check(isValidTask(task, config), "Valid baseline task");
    checkClose(task.utilization(), 0.12, "Individual utilization is Ci / Ti");
    check(!isValidTask({0, 3, 25, 25, 0}, config), "Task ID must be positive");
    check(!isValidTask({1, 0, 25, 25, 0}, config), "Execution time must be positive");
    check(!isValidTask({1, 26, 25, 25, 0}, config), "Execution time must fit inside the deadline");
    check(!isValidTask({1, 3, 19, 19, 0}, config), "Period must be in the configured range");
    check(!isValidTask({1, 3, 25, 24, 0}, config), "Deadline must equal period");
    check(!isValidTask({1, 3, 25, 25, 1}, config), "Baseline offset must be zero");
}

void testDefaultGeneration()
{
    const Config config;
    const auto first = generateTasks(config);
    const auto second = generateTasks(config);
    constexpr std::array expectedPeriods{80, 62, 77, 32, 20, 99, 27, 31, 26, 58};
    constexpr std::array expectedExecutions{3, 3, 3, 2, 1, 19, 1, 2, 1, 2};

    check(first.attempts == 1 && second.attempts == first.attempts, "Default seed attempt count");
    check(first.tasks.size() == expectedPeriods.size() && second.tasks.size() == first.tasks.size(),
          "Generation should produce ten tasks on each run");
    for (std::size_t row = 0; row < first.tasks.size(); ++row) {
        const auto& task = first.tasks[row];
        const auto& repeated = second.tasks[row];
        check(isValidTask(task, config), "Generated task must satisfy baseline constraints");
        check(task.id == static_cast<int>(row + 1) && task.period == expectedPeriods[row]
              && task.execution == expectedExecutions[row], "Default seeded task fixture");
        check(std::tie(task.id, task.execution, task.period, task.deadline, task.offset) ==
                  std::tie(repeated.id, repeated.execution, repeated.period, repeated.deadline, repeated.offset),
              "Identical configurations must produce identical task data");
    }

    const auto metrics = calculateMetrics(first.tasks, config.target);
    checkClose(metrics.utilization, 0.603764790805948, "Default actual utilization");
    check(metrics.difference <= utilizationTolerance, "Default task set must meet tolerance");
    check(metrics.hyperperiod == 3887563680ULL, "Default hyperperiod exceeds signed 32-bit range");
    check(metrics.totalJobs == 1002855655ULL, "Default total job count");
    check(metrics.jobs.size() == first.tasks.size() && metrics.jobs[5] == 39268320ULL,
          "Default selected-task job count");
}

void testGenerationLimits()
{
    Config config;
    config.target = 0.22;
    config.maxAttempts = 1;
    const auto first = generateTasks(config);
    check(first.tasks.empty() && first.attempts == 1, "A rejected period draw counts as an attempt");
    config.maxAttempts = 100;
    const auto retried = generateTasks(config);
    check(retried.tasks.size() == 10 && retried.attempts > 1 && retried.attempts <= config.maxAttempts,
          "Generation can find a later period draw within the limit");
    check(calculateMetrics(retried.tasks, config.target).difference <= utilizationTolerance,
          "Retried generation also meets tolerance");

    config.minPeriod = config.maxPeriod = 20;
    config.target = 0.625;
    config.maxAttempts = 3;
    const auto exhausted = generateTasks(config);
    check(exhausted.tasks.empty() && exhausted.attempts == 3, "Unreachable fixed-period grid exhausts the limit");

    config.minPeriod = config.maxPeriod = 10;
    config.target = 0.98;
    const auto boundary = generateTasks(config);
    check(boundary.tasks.size() == 10, "Tolerance includes the 0.02 boundary");
    checkClose(calculateMetrics(boundary.tasks, config.target).difference, utilizationTolerance,
               "Tolerance boundary has the expected difference");
}

void testMetrics()
{
    const auto metrics = calculateMetrics({{1, 1, 4, 4, 0}, {2, 2, 6, 6, 0}}, 0.6);
    checkClose(metrics.utilization, 7.0 / 12.0, "Total utilization sums the individual utilizations");
    checkClose(metrics.difference, 1.0 / 60.0, "Utilization difference is absolute");
    check(metrics.hyperperiod == 12, "The LCM of 4 and 6 is 12");
    check(metrics.jobs == std::vector<std::uint64_t>{3, 2}, "Per-task jobs are H / Ti");
    check(metrics.totalJobs == 5, "Total jobs sum per-task job counts");

    const Task first{1, 1, 2147483647, 2147483647, 0};
    const Task second{2, 1, 2147483629, 2147483629, 0};
    const auto lcmOverflow = calculateMetrics({first, second, {3, 1, 2147483587, 2147483587, 0}}, 0.6);
    check(!lcmOverflow.hyperperiod && !lcmOverflow.totalJobs && lcmOverflow.jobs.empty(),
          "Hyperperiod overflow makes job counts unavailable");
    check(lcmOverflow.utilization > 0.0, "Utilization survives hyperperiod overflow");

    const auto sumOverflow = calculateMetrics({first, second, {3, 1, 3, 3, 0},
                                               {4, 1, 1, 1, 0}, {5, 1, 1, 1, 0}}, 0.6);
    check(sumOverflow.hyperperiod && !sumOverflow.totalJobs && sumOverflow.jobs.size() == 5,
          "Job sum overflow preserves hyperperiod and individual job counts");
}

} // namespace

int main()
{
    try {
        testValidation();
        testDefaultGeneration();
        testGenerationLimits();
        testMetrics();
        std::cout << "Phase 1 core tests passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
