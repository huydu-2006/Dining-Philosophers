# Dining Philosophers

This repository simulates the **Dining Philosophers** problem (Dijkstra, 1965)
in **C11 + POSIX pthreads**. It demonstrates a deadlock-prone naive version and
three classical synchronization solutions. Each solution is evaluated with
quantitative metrics: throughput, waiting time, and fairness.

## Programs

| Program | Technique | Behavior |
|---------|-----------|----------|
| `naive` | No resource ordering | **Has a valid execution path to deadlock**; a watchdog detects and reports it |
| `resource_hierarchy` | Resource ordering (breaks C4) | Acquires forks in increasing index order |
| `arbitrator` | Waiter/arbitrator (breaks C4 in the current code) | A global mutex serializes the fork-acquisition phase |
| `tanenbaum` | Monitor + condition variables (breaks C2) | THINKING/HUNGRY/EATING state machine |

C2 means *Hold and Wait*, and C4 means *Circular Wait* in the Coffman
deadlock conditions. See the report for details.

## Requirements

- CMake >= 3.10
- A C11-capable compiler (GCC or Clang)
- POSIX pthreads (available on Linux and macOS)

## Build

### Option 1 - CMake (recommended)

```bash
cmake -S . -B build
cmake --build build
```

The four executables are generated under `build/`.

### Option 2 - direct gcc commands

All programs share utility code from `src/util/configuration.c`:

```bash
gcc -std=c11 -Wall -Wextra -Isrc src/naive.c src/util/configuration.c -o naive -lpthread
gcc -std=c11 -Wall -Wextra -Isrc src/arbitrator.c src/util/configuration.c -o arbitrator -lpthread
gcc -std=c11 -Wall -Wextra -Isrc src/resource_hierarchy.c src/util/configuration.c -o resource_hierarchy -lpthread
gcc -std=c11 -Wall -Wextra -Isrc src/tanenbaum.c src/util/configuration.c -o tanenbaum -lpthread
```

## Run

```bash
./build/naive               # demonstrates an execution path that may deadlock
./build/resource_hierarchy
./build/arbitrator
./build/tanenbaum
```

- `naive` blocks if the scheduler brings all five philosophers into a state
  where each holds one fork and waits for the next fork. If that state lasts
  longer than `DEADLOCK_TIMEOUT_MS = 2000ms`, the watchdog prints a
  *DEADLOCK DETECTED* message and exits. Because thinking/eating times are
  randomized, the exact deadlock time is not fixed across runs.
- The three deadlock-free programs read `SIMULATION_DURATION_SEC = 60` seconds
  from `src/util/configuration.h`.

## Output

The terminal log uses ANSI colors for philosopher states:

| Color | State |
|-------|-------|
| Red | THINKING |
| Blue | HUNGRY |
| Green | EATING |
| No color | Released forks |
| Cyan | Granted by the arbitrator/monitor |

At the end of each run, the program prints the number of meals per
philosopher, total/average waiting time, **throughput** (meals/second), and
fairness `Delta = max - min` over meal counts.

## Report

The full report, including theory, implementation notes, and benchmark
results, is under `report/`:

- Read: `report/report.pdf`
- Rebuild: `cd report && latexmk -pdf report.tex`

## Project Structure

```text
.
|-- CMakeLists.txt
|-- README.md
|-- report/                 # LaTeX source, PDF, benchmark data
`-- src/
    |-- naive.c             # deadlock demo + watchdog
    |-- arbitrator.c
    |-- resource_hierarchy.c
    |-- tanenbaum.c
    `-- util/
        |-- configuration.h/.c   # simulation parameters and helpers
        `-- color.h              # ANSI color codes
```
