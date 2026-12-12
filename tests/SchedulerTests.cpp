#include "JobGenerator.h"
#include "TaskGenerator.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void testJobGeneration()
{
    const std::vector<phase1::Task> tasks{{2, 2, 6, 6, 0}, {1, 1, 4, 4, 0}};
    const auto plan = phase2::planSimulation(tasks);
    check(plan.allowed() && plan.metrics.hyperperiod == 12 && plan.metrics.totalJobs == 5,
          "Reuse exact Phase 1 hyperperiod and job counts");
    const auto jobs = phase2::generateJobs(tasks);
    check(jobs.size() == 5 && jobs[0].id() == "T1-J1", "Deterministic job IDs and order");
    check(jobs.back().release == 8 && jobs.back().deadline == 12, "Half-open release boundary");
    for (const auto& job : jobs) {
        check(job.release < 12 && job.deadline <= 12 && job.remaining == job.required
              && !job.completion && !job.completed() && !job.deadlineMiss, "Initial job state");
    }
    check(!phase2::planSimulation({}).allowed(), "Reject empty task sets");
    check(!phase2::planSimulation({{1, 1, 5, 5, 1}}).allowed(), "Reject unsupported offsets");
    check(!phase2::planSimulation({{1, 1, 5, 4, 0}}).allowed(), "Reject unsupported deadlines");
    check(!phase2::planSimulation({{1, 1, 5, 5, 0}, {1, 1, 5, 5, 0}}).allowed(),
          "Reject duplicate IDs");
    const auto largeTicks = phase2::generateJobs({{1, 1, 2147483647, 2147483647, 0}});
    check(largeTicks.size() == 1 && largeTicks[0].deadline == 2147483647,
          "Large tick ranges with few jobs remain supported");
}

void testResourceChecks()
{
    using phase2::PlanError;
    const auto baseline = phase2::planSimulation(phase1::generateTasks({}).tasks);
    check(baseline.error == PlanError::ResourceLimit
          && baseline.metrics.hyperperiod == 3887563680ULL
          && baseline.metrics.totalJobs == 1002855655ULL
          && baseline.estimatedBytes == 1024ULL * 1024 + 1002855655ULL * 4096,
          "Default billion-job set is rejected before job allocation with exact estimates");
    bool rejected = false;
    try { phase2::generateJobs(phase1::generateTasks({}).tasks); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "Generation enforces preflight");
    const phase1::Task a{1, 1, 2147483647, 2147483647, 0};
    const phase1::Task b{2, 1, 2147483629, 2147483629, 0};
    check(phase2::planSimulation({a, b, {3, 1, 2147483587, 2147483587, 0}}).error
          == PlanError::HyperperiodOverflow, "Reject LCM overflow");
    check(phase2::planSimulation({a, b, {3, 1, 3, 3, 0}, {4, 1, 1, 1, 0},
                                 {5, 1, 1, 1, 0}}).error == PlanError::JobCountOverflow,
          "Reject total job count overflow");
    check(phase2::planSimulation({a, b, {3, 1, 1, 1, 0}}).error == PlanError::MemoryOverflow,
          "Reject memory estimate overflow");
}
} // namespace

int main()
{
    try {
        testJobGeneration();
        testResourceChecks();
        std::cout << "Phase 2 scheduler tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
