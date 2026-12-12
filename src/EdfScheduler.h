#pragma once

#include "JobGenerator.h"

namespace phase2 {

struct Schedule {
    Tick hyperperiod = 0;
    std::vector<Job> jobs;
};

Schedule simulateEdf(const std::vector<phase1::Task>& tasks);

} // namespace phase2
