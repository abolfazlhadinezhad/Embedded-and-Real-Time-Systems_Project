#pragma once

#include "JobGenerator.h"

namespace phase2 {

enum class SegmentStatus { Executing, Idle };

struct ExecutionSegment {
    Tick start;
    Tick end;
    std::optional<std::size_t> job; // Index into Schedule::jobs; absent for idle.
    SegmentStatus status;
};

struct IdleInterval {
    Tick start;
    Tick end;
    Tick duration() const { return end - start; }
};

struct Schedule {
    Tick hyperperiod = 0;
    std::vector<Job> jobs;
    std::vector<ExecutionSegment> segments;
    std::uint64_t preemptions = 0;
    std::vector<bool> preemptedJobs;
    std::uint64_t deadlineMisses = 0;
    std::vector<IdleInterval> idle;
    Tick totalIdle = 0;
    double idleRatio = 0.0; // Percent of [0,H).
    Tick busyTime = 0;
    double observedUtilization = 0.0; // Percent of [0,H).
    std::uint64_t completedJobs = 0;
    std::uint64_t incompleteJobs = 0;
    std::uint64_t lateCompletedJobs = 0;
    double theoreticalUtilization = 0.0;
    bool utilizationTestApplicable = false;
    bool theoreticallySchedulable = false;
};

Schedule simulateEdf(const std::vector<phase1::Task>& tasks);

} // namespace phase2
