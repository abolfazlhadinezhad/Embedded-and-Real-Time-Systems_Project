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

struct Schedule {
    Tick hyperperiod = 0;
    std::vector<Job> jobs;
    std::vector<ExecutionSegment> segments;
};

Schedule simulateEdf(const std::vector<phase1::Task>& tasks);

} // namespace phase2
