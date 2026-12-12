#pragma once

#include "TaskMetrics.h"

#include <string>

namespace phase2 {

using Tick = std::uint64_t;

struct Job {
    int taskId;
    std::uint64_t index; // One-based display index; the release formula uses index - 1.
    Tick release;
    Tick deadline;
    Tick required;
    Tick remaining;
    std::optional<Tick> completion;
    bool deadlineMiss = false;

    std::string id() const;
    bool completed() const { return remaining == 0; }
};

enum class PlanError { None, InvalidTasks, HyperperiodOverflow, JobCountOverflow,
                       MemoryOverflow, ResourceLimit };

// Covers jobs, event queues, segments, and the GUI tables with conservative headroom.
inline constexpr std::uint64_t maxSimulationJobs = 20000;
inline constexpr std::uint64_t maxSimulationBytes = 128ULL * 1024 * 1024;
inline constexpr std::uint64_t estimatedBytesPerJob = 4096;
inline constexpr std::uint64_t simulationBaseBytes = 1024 * 1024;

struct SimulationPlan {
    phase1::Metrics metrics;
    std::optional<std::uint64_t> estimatedBytes;
    PlanError error = PlanError::None;
    bool allowed() const { return error == PlanError::None; }
};

SimulationPlan planSimulation(const std::vector<phase1::Task>& tasks);
std::vector<Job> generateJobs(const std::vector<phase1::Task>& tasks);

} // namespace phase2
