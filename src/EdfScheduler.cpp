#include "EdfScheduler.h"

#include <algorithm>
#include <numeric>
#include <queue>
#include <tuple>

namespace phase2 {

Schedule simulateEdf(const std::vector<phase1::Task>& tasks)
{
    Schedule result;
    result.jobs = generateJobs(tasks); // Performs preflight before allocating jobs.
    result.hyperperiod = *phase1::calculateMetrics(tasks, 0.0).hyperperiod;
    auto& jobs = result.jobs;
    result.preemptedJobs.resize(jobs.size(), false);
    std::vector<std::size_t> deadlines(jobs.size());
    std::iota(deadlines.begin(), deadlines.end(), 0);
    std::sort(deadlines.begin(), deadlines.end(), [&jobs](std::size_t a, std::size_t b) {
        return jobs[a].deadline < jobs[b].deadline;
    });
    std::size_t nextDeadline = 0;
    const auto checkDeadlines = [&](Tick time) {
        while (nextDeadline < deadlines.size() && jobs[deadlines[nextDeadline]].deadline <= time) {
            auto& job = jobs[deadlines[nextDeadline++]];
            if (!job.completed()) {
                job.deadlineMiss = true;
                ++result.deadlineMisses;
            }
        }
    };
    const auto later = [&jobs](std::size_t a, std::size_t b) {
        return std::tie(jobs[a].deadline, jobs[a].taskId, jobs[a].index)
             > std::tie(jobs[b].deadline, jobs[b].taskId, jobs[b].index);
    };
    std::priority_queue<std::size_t, std::vector<std::size_t>, decltype(later)> ready(later);
    std::size_t nextRelease = 0;
    Tick now = 0;
    std::optional<std::size_t> previous;
    while (now < result.hyperperiod) {
        while (nextRelease < jobs.size() && jobs[nextRelease].release == now) {
            ready.push(nextRelease++);
        }
        const Tick release = nextRelease < jobs.size()
            ? jobs[nextRelease].release : result.hyperperiod;
        const Tick deadline = nextDeadline < deadlines.size()
            ? jobs[deadlines[nextDeadline]].deadline : result.hyperperiod;
        if (ready.empty()) {
            const Tick end = std::min(release, deadline);
            if (!result.segments.empty() && !result.segments.back().job) {
                result.segments.back().end = end;
                result.idle.back().end = end;
            } else {
                result.segments.push_back({now, end, std::nullopt, SegmentStatus::Idle});
                result.idle.push_back({now, end});
            }
            result.totalIdle += end - now;
            now = end;
            checkDeadlines(now);
            continue;
        }
        const auto selected = ready.top();
        ready.pop();
        if (previous && *previous != selected && !jobs[*previous].completed()) {
            ++result.preemptions;
            result.preemptedJobs[*previous] = true;
        }
        previous = selected;
        auto& job = jobs[selected];
        // Subtract first to avoid overflowing now + remaining near the tick limit.
        const Tick elapsed = std::min({job.remaining, release - now, deadline - now,
                                       result.hyperperiod - now});
        if (!result.segments.empty() && result.segments.back().job == selected
            && result.segments.back().end == now) {
            result.segments.back().end = now + elapsed;
        } else {
            result.segments.push_back({now, now + elapsed, selected, SegmentStatus::Executing});
        }
        now += elapsed;
        job.remaining -= elapsed;
        if (job.completed()) {
            job.completion = now;
        } else {
            ready.push(selected);
        }
        // Completion is recorded first, including at H. Missed jobs stay ready.
        checkDeadlines(now);
    }
    result.idleRatio = 100.0 * static_cast<double>(result.totalIdle) / result.hyperperiod;
    result.busyTime = result.hyperperiod - result.totalIdle;
    result.observedUtilization = 100.0 * static_cast<double>(result.busyTime) / result.hyperperiod;
    const auto metrics = phase1::calculateMetrics(tasks, 0.0);
    result.theoreticalUtilization = 100.0 * metrics.utilization;
    result.utilizationTestApplicable = std::all_of(tasks.begin(), tasks.end(), [](const auto& task) {
        return task.execution > 0 && task.period > 0 && task.deadline == task.period
            && task.offset == 0;
    });
    result.theoreticallySchedulable = result.utilizationTestApplicable && metrics.utilization <= 1.0;
    for (const auto& job : jobs) {
        if (job.completed()) {
            ++result.completedJobs;
            if (*job.completion > job.deadline) ++result.lateCompletedJobs;
        } else {
            ++result.incompleteJobs;
        }
    }
    return result;
}

} // namespace phase2
