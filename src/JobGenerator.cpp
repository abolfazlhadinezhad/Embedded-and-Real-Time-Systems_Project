#include "JobGenerator.h"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <unordered_set>

namespace phase2 {

std::string Job::id() const
{
    return "T" + std::to_string(taskId) + "-J" + std::to_string(index);
}

SimulationPlan planSimulation(const std::vector<phase1::Task>& tasks)
{
    SimulationPlan plan;
    std::unordered_set<int> ids;
    if (tasks.empty()) {
        plan.error = PlanError::InvalidTasks;
        return plan;
    }
    for (const auto& task : tasks) {
        if (task.id <= 0 || !ids.insert(task.id).second || task.period <= 0
            || task.execution <= 0 || task.execution > task.period
            || task.deadline != task.period || task.offset != 0) {
            plan.error = PlanError::InvalidTasks;
            return plan;
        }
    }
    plan.metrics = phase1::calculateMetrics(tasks, 0.0);
    if (!plan.metrics.hyperperiod) {
        plan.error = PlanError::HyperperiodOverflow;
    } else if (!plan.metrics.totalJobs) {
        plan.error = PlanError::JobCountOverflow;
    } else {
        const auto count = *plan.metrics.totalJobs;
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if (count > (maximum - simulationBaseBytes) / estimatedBytesPerJob) {
            plan.error = PlanError::MemoryOverflow;
        } else {
            plan.estimatedBytes = simulationBaseBytes + count * estimatedBytesPerJob;
            if (count > maxSimulationJobs || *plan.estimatedBytes > maxSimulationBytes
                || count > std::numeric_limits<std::size_t>::max() / sizeof(Job)) {
                plan.error = PlanError::ResourceLimit;
            }
        }
    }
    return plan;
}

std::vector<Job> generateJobs(const std::vector<phase1::Task>& tasks)
{
    const auto plan = planSimulation(tasks);
    if (!plan.allowed()) {
        throw std::invalid_argument("Task set is invalid, overflows, or exceeds simulation resources");
    }
    std::vector<Job> jobs;
    jobs.reserve(static_cast<std::size_t>(*plan.metrics.totalJobs));
    for (std::size_t i = 0; i < tasks.size(); ++i) {
        const auto& task = tasks[i];
        const auto period = static_cast<Tick>(task.period);
        // H is a multiple of T, so both products below are bounded by H.
        for (std::uint64_t k = 0; k < plan.metrics.jobs[i]; ++k) {
            const Tick release = k * period;
            jobs.push_back({task.id, k + 1, release, release + period,
                            static_cast<Tick>(task.execution),
                            static_cast<Tick>(task.execution), std::nullopt, false});
        }
    }
    std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) {
        return std::tie(a.release, a.taskId, a.index) < std::tie(b.release, b.taskId, b.index);
    });
    return jobs;
}

} // namespace phase2
