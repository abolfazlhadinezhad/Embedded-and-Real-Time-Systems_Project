#pragma once

#include "Task.h"

#include <vector>

namespace phase1 {

struct GenerationResult {
    std::vector<Task> tasks;
    int attempts = 0;
};

GenerationResult generateTasks(const Config& config);

} // namespace phase1
