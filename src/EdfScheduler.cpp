#include "EdfScheduler.h"

#include <algorithm>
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
        if (ready.empty()) {
            now = release;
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
        const Tick elapsed = std::min({job.remaining, release - now, result.hyperperiod - now});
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
    }
    return result;
}

} // namespace phase2
