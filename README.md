# Periodic Task Scheduler

A Windows desktop application for Phases 1 and 2 of the Embedded and Real-Time Systems project. It generates reproducible sets of independent periodic tasks, then simulates a task set with preemptive Earliest Deadline First (EDF) over one complete hyperperiod. The application shows execution and idle intervals, individual job results, processor utilization, deadline misses, and a Gantt chart. The Persian interface uses RTL layout and the supplied IRANSansX fonts.

## Set up the Windows toolchain

Use MSYS2 UCRT64 for a matching compiler and Qt kit. The project requires C++17, Qt 6.5 or later, and CMake 3.21 or later. The build was verified on Windows with GCC 13.1.0, Qt 6.5.1, CMake 3.26.4, and Ninja 1.11.1. [MSYS2 environments](https://www.msys2.org/docs/environments/)

Open the MSYS2 UCRT64 shell and install the build tools. Follow any restart instructions shown by MSYS2 during the update. [MSYS2 package management](https://www.msys2.org/docs/package-management/)

```bash
pacman -Syu
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-qt6-base
```

In PowerShell, including the VS Code integrated terminal, run these commands from the repository root. Adjust the toolchain path if MSYS2 is installed elsewhere.

```powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
.\build\PeriodicTaskGenerator.exe
```

In VS Code, the C/C++ and CMake Tools extensions support source navigation and CMake builds. Start VS Code from the configured shell or make the same toolchain available in its environment. The GUI test requires a Windows desktop session. Set `-DBUILD_TESTING=OFF` at configure time for an application-only build.

To assemble a runnable Windows folder with its Qt libraries and platform plugin, use CMake's install step. Keep the contents of the resulting folder together.

```powershell
cmake --install build --prefix (Join-Path $PWD 'out/Phase1Windows')
.\out\Phase1Windows\bin\PeriodicTaskGenerator.exe
```

## Generate and inspect tasks

| Input | Default |
|---|---:|
| Number of tasks | 10 |
| Target utilization | 0.60 |
| Minimum period | 20 ticks |
| Maximum period | 100 ticks |
| Random seed | 12345 |
| Maximum attempts | 10000 |

Enter at least 10 tasks, positive integer periods with the minimum at or below the maximum, a target in `(0, 1]`, a 32-bit unsigned seed, and a positive attempt limit. The form accepts Persian and ASCII digits. Each task has an integer execution time `Ci`, period `Ti`, relative deadline `Di = Ti`, and offset `Oi = 0`. All times use ticks.

Each attempt samples periods with `std::mt19937` and starts execution times at one tick. The generator divides the remaining utilization among the tasks, rounds the resulting increments down to ticks, then rounds the residual using the longest period. It accepts a set when the utilization is within 0.02 of the target and within single-processor capacity. Otherwise it retries up to the configured limit. An identical configuration and seed reproduce the same task set.

Results show total utilization, absolute difference from target, `H = LCM(Ti)`, total jobs, and generation attempts. The task table shows `Ui = Ci / Ti`. Select a row to see its job count `H / Ti`. The default seed produces 10 tasks in one attempt with utilization `0.603765`, a hyperperiod of `3887563680` ticks, and `1002855655` jobs. The application calculates the counts without constructing individual jobs. If a count exceeds the unsigned 64-bit range, Results marks the corresponding metric as overflow. A hyperperiod overflow also makes the job counts unavailable.

## Phase 2 EDF simulation

On the task tab, generate a set with Phase 1 or import its existing CSV. Open the
simulation tab and select **Run EDF Simulation**. The simulator schedules jobs
by absolute deadline and breaks ties by task ID and job index. For this Phase 1
baseline, offsets are zero and relative deadlines equal periods, so utilization
`U = sum(Ci / Ti)` is a necessary and sufficient EDF test on one preemptive
processor. The results state the theoretical test and compare it with measured
utilization and deadline misses.

Jobs are released at `k * Ti` in the half-open simulation interval `[0,H)`; jobs
released at `H` are excluded. The scheduler checks completions before deadlines,
so completion exactly at a deadline counts as on time. It retains unfinished
jobs and their remaining execution time at `H`. The result tabs contain a
time-ordered execution table, a job summary, merged idle intervals, and a Gantt
chart drawn from the recorded schedule segments.

## CSV format

### Simulation resource limits

Simulation preflight reuses the overflow-checked 64-bit LCM and exact job counts
before allocating jobs. Full simulation is limited to 20,000 jobs and a
conservative 128 MiB estimate (1 MiB base plus 4 KiB per job for jobs, event
queues, execution segments, and results tables). The estimate is checked for
overflow. It is a planning estimate, not a measurement of process memory;
allocation failures also produce an error instead of a partial schedule. The
limits bound jobs and result rows rather than ticks, so long periods with few
jobs remain supported. If a set exceeds the limit, the GUI reports its exact
hyperperiod and job count before the simulation begins. It never truncates a
schedule or changes task parameters.

Save CSV exports the task set currently displayed and its original configuration. Load CSV restores the saved settings and recalculates the utilization and job counts. Invalid input or a failed import preserves the previous result.

The file is UTF-8 with one header row and one comma-separated numeric row per task. The settings and generation attempt count repeat on each row.

```csv
ID,Ci,Ti,Di,Oi,Ui,TaskCount,TargetUtilization,MinPeriod,MaxPeriod,RandomSeed,MaxAttempts,GenerationAttempts
```

Use a decimal point in the CSV. The import checks column names, numeric fields, unique positive IDs, the task constraints (including `Ci <= Ti`), and consistent metadata. It computes `Ui` from `Ci` and `Ti`.

## Repository

| Path | Contents |
|---|---|
| `src/` | Qt window and fonts, task model, deterministic generator, metrics, and CSV |
| `font/` | Supplied IRANSansX TTFs. The app embeds Regular, Medium, and Bold |
| `tests/` | Core calculation, CSV, and Windows GUI tests |
| `docs/` | [Persian Phase 1 report](docs/Phase1_Report.pdf) |
| `CMakeLists.txt` | Build, test, and Windows packaging targets |
