#include "JobGenerator.h"
#include "EdfScheduler.h"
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

void testEdfExecution()
{
    const auto single = phase2::simulateEdf({{1, 2, 5, 5, 0}});
    check(single.hyperperiod == 5 && single.jobs.size() == 1
          && single.jobs[0].completion == 2 && single.jobs[0].remaining == 0,
          "Single task executes and completes");
    const auto exact = phase2::simulateEdf({{1, 5, 5, 5, 0}});
    check(exact.jobs[0].completion == 5, "Complete at H without releasing another job");
    const std::vector<phase1::Task> fixture{{1, 12, 40, 40, 0}, {2, 2, 10, 10, 0}};
    const auto first = phase2::simulateEdf(fixture);
    const auto repeated = phase2::simulateEdf(fixture);
    check(first.preemptions == 1 && first.preemptedJobs[0],
          "Required two-task unit fixture has exactly one real preemption");
    check(first.deadlineMisses == 0 && exact.deadlineMisses == 0,
          "Preemption is schedulable; completion exactly at deadline H is not a miss");
    check(single.preemptions == 0 && exact.preemptions == 0,
          "Initial dispatch and idle transitions do not count as preemptions");
    std::vector<std::pair<phase2::Tick, phase2::Tick>> taskOneSegments;
    for (const auto& segment : first.segments) {
        check(segment.start < segment.end, "Segments are positive half-open intervals");
        if (!segment.job) continue;
        if (first.jobs[*segment.job].taskId == 1) {
            taskOneSegments.emplace_back(segment.start, segment.end);
        }
    }
    check(taskOneSegments == std::vector<std::pair<phase2::Tick, phase2::Tick>>{{2, 10}, {12, 16}},
          "Required preemption fixture records exact disjoint T1 segments");
    const auto continuous = phase2::simulateEdf({{1, 8, 10, 10, 0}, {2, 1, 5, 5, 0}});
    check(continuous.segments[1].start == 1 && continuous.segments[1].end == 9,
          "Uninterrupted execution stays one segment across a later-deadline release");
    check(continuous.preemptions == 0, "Later deadlines do not preempt and completion switches do not count");
    check(first.hyperperiod == 40 && first.jobs.size() == 5
          && std::abs(phase1::calculateMetrics(fixture, 0).utilization - 0.5) < 1e-12,
          "User preemption unit fixture has H=40 and U=0.5");
    check(first.theoreticalUtilization == 50.0 && first.busyTime == 20
          && first.observedUtilization == 50.0 && first.completedJobs == 5
          && first.incompleteJobs == 0 && first.utilizationTestApplicable
          && first.theoreticallySchedulable, "Preemption fixture theoretical and observed statistics");
    for (std::size_t i = 0; i < first.jobs.size(); ++i) {
        check(first.jobs[i].completion == repeated.jobs[i].completion, "Deterministic completions");
        if (first.jobs[i].taskId == 1) {
            check(first.jobs[i].completion == 16, "Preempted job resumes with preserved remaining time");
        }
    }
    const auto ties = phase2::simulateEdf({{2, 1, 5, 5, 0}, {1, 1, 5, 5, 0}});
    check(ties.jobs[0].taskId == 1 && ties.jobs[0].completion == 1
          && ties.jobs[1].completion == 2, "Equal deadlines choose lowest task ID");
    const auto large = phase2::simulateEdf({{1, 1, 2147483647, 2147483647, 0}});
    check(large.jobs[0].completion == 1, "Large H uses events, not a tick loop");
}

void testIdleIntervals()
{
    const auto single = phase2::simulateEdf({{1, 2, 5, 5, 0}});
    check(single.idle.size() == 1 && single.idle[0].start == 2 && single.idle[0].end == 5
          && single.totalIdle == 3 && single.idleRatio == 60.0 && single.busyTime == 2
          && single.observedUtilization == 40.0 && single.completedJobs == 1
          && single.incompleteJobs == 0 && single.utilizationTestApplicable
          && single.theoreticallySchedulable, "Single task intervals and scheduling statistics");
    const auto merged = phase2::simulateEdf({{1, 1, 4, 4, 0}, {2, 1, 6, 6, 0}});
    phase2::Tick end = 0;
    phase2::Tick idle = 0;
    bool previousIdle = false;
    for (const auto& segment : merged.segments) {
        check(segment.start == end && segment.end > segment.start, "Segments tile [0,H) without gaps");
        check(!(previousIdle && !segment.job), "Adjacent idle segments must be merged");
        if (!segment.job) idle += segment.end - segment.start;
        previousIdle = !segment.job;
        end = segment.end;
    }
    check(end == 12 && idle == 7 && merged.totalIdle == 7, "Idle duration is exact across deadlines");
}

void testDeadlineMisses()
{
    const auto boundary = phase2::simulateEdf({{1, 4, 5, 5, 0}, {2, 4, 5, 5, 0}});
    check(boundary.deadlineMisses == 1 && boundary.jobs.size() == 2
          && boundary.jobs[0].completion == 4 && !boundary.jobs[0].deadlineMiss
          && boundary.jobs[1].remaining == 3 && !boundary.jobs[1].completion
          && boundary.jobs[1].deadlineMiss, "Misses at H preserve unfinished work and no new release");
    check(boundary.completedJobs == 1 && boundary.incompleteJobs == 1, "Count incomplete jobs at H");
    const auto overload = phase2::simulateEdf({{1, 3, 4, 4, 0}, {2, 4, 5, 5, 0}});
    std::uint64_t misses = 0;
    bool lateCompletion = false;
    for (const auto& job : overload.jobs) {
        if (job.deadlineMiss) ++misses;
        if (job.completion && *job.completion > job.deadline) {
            lateCompletion = true;
            check(job.deadlineMiss, "Late completion retains deadline miss");
        }
    }
    check(lateCompletion && misses == overload.deadlineMisses && misses > 0,
          "Overload keeps missed jobs and counts each miss once");
    check(overload.utilizationTestApplicable && !overload.theoreticallySchedulable
          && overload.theoreticalUtilization > 100.0,
          "Applicable EDF analysis marks utilization above one unschedulable");
}
} // namespace

int main()
{
    try {
        testJobGeneration();
        testResourceChecks();
        testEdfExecution();
        testDeadlineMisses();
        testIdleIntervals();
        std::cout << "Phase 2 scheduler tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
