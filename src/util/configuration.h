#ifndef configuration_h
#define configuration_h

#include <stddef.h>
#include <stdatomic.h>

// ── Simulation parameters ─────────────────────────────────────────────────────

#define NUM_PHILOSOPHERS    5
#define SIMULATION_DURATION_SEC 60
#define THINKING_MIN_MS     400
#define THINKING_MAX_MS     800
#define EATING_MIN_MS       400
#define EATING_MAX_MS       800
#define FORK_HOLD_DELAY_MS  150   // trễ giữa 2 lần lock — mở rộng cửa sổ deadlock
#define DEADLOCK_TIMEOUT_MS 2000  // watchdog threshold (ms)

// ── Shared types ──────────────────────────────────────────────────────────────

typedef enum { THINKING = 0, HUNGRY = 1, EATING = 2 } PhilosopherState;

typedef struct {
    size_t       id;
    size_t       fork_left;
    size_t       fork_right;
    size_t       left;                // left neighbor index
    size_t       right;               // right neighbor index
    size_t       meals_eaten;
    size_t       total_wait_ms;
    long long    hungry_start_ms;
    unsigned int rng_seed;
    atomic_int   state;
} Philosopher;

// ── Utility functions (defined in configuration.c) ───────────────────────────

size_t    randint(unsigned int *seed, size_t lo, size_t hi);
long long now_ms(void);
void      sleep_ms(size_t ms);

#endif
