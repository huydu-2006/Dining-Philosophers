#include "util/configuration.h"
#include "util/color.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

// Kiểm tra giá trị trả về của các hàm pthread (trả về mã lỗi, không phải errno).
#define PCHECK(call)                                                       \
    do {                                                                   \
        int _rc = (call);                                                  \
        if (_rc != 0) {                                                    \
            fprintf(stderr, "%s:%d: %s failed: %s\n",                      \
                    __FILE__, __LINE__, #call, strerror(_rc));             \
            exit(EXIT_FAILURE);                                            \
        }                                                                  \
    } while (0)

pthread_mutex_t forks[NUM_PHILOSOPHERS];
pthread_mutex_t output_lock;
atomic_bool      stop_simulation;

Philosopher philosophers[NUM_PHILOSOPHERS];

// ── Philosopher lifecycle ─────────────────────────────────────────────────────

void think(Philosopher *p) {
    atomic_store(&p->state, THINKING);
    size_t ms = randint(&p->rng_seed, THINKING_MIN_MS, THINKING_MAX_MS);
    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_RED "[%zu] thinking %zums\n" ANSI_RESET, p->id, ms);
    fflush(stdout);
    pthread_mutex_unlock(&output_lock);
    sleep_ms(ms);
}

/*
 * BUG (intentional): không có resource ordering.
 * Với N=5 triết gia ngồi vòng tròn:
 *   P0 lấy fork0, chờ fork1
 *   P1 lấy fork1, chờ fork2
 *   P2 lấy fork2, chờ fork3
 *   P3 lấy fork3, chờ fork4
 *   P4 lấy fork4, chờ fork0   ← vòng tròn khép kín → deadlock
 */
void acquire_forks_naive(Philosopher *p) {
    atomic_store(&p->state, HUNGRY);
    p->hungry_start_ms = now_ms();

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_BLUE "    [%zu] HUNGRY — taking left fork %zu first\n" ANSI_RESET, p->id, p->fork_left);
    pthread_mutex_unlock(&output_lock);

    // Bước 1: lấy fork trái (không quan tâm chỉ số lớn hay nhỏ)
    pthread_mutex_lock(&forks[p->fork_left]);

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_CYAN "    [%zu] has fork %zu, waiting for fork %zu...\n" ANSI_RESET,
           p->id, p->fork_left, p->fork_right);
    pthread_mutex_unlock(&output_lock);

    // Delay cố ý: mở rộng cửa sổ thời gian để các triết gia khác
    // cũng kịp lấy fork trái của họ trước khi bất kỳ ai lấy fork phải.
    // Đây là điều kiện đủ để circular wait hình thành.
    sleep_ms(FORK_HOLD_DELAY_MS);

    // Bước 2: lấy fork phải — có thể block mãi mãi nếu deadlock
    pthread_mutex_lock(&forks[p->fork_right]);

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_CYAN "    [%zu] has both forks (%zu, %zu)\n" ANSI_RESET,
           p->id, p->fork_left, p->fork_right);
    pthread_mutex_unlock(&output_lock);

    atomic_store(&p->state, EATING);
}

void eat(Philosopher *p) {
    size_t ms = randint(&p->rng_seed, EATING_MIN_MS, EATING_MAX_MS);
    long long wait = now_ms() - p->hungry_start_ms;
    p->meals_eaten++;

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_GREEN "        [%zu] EATING %zums (waited %lldms)\n" ANSI_RESET, p->id, ms, wait);
    pthread_mutex_unlock(&output_lock);

    sleep_ms(ms);
}

void release_forks(Philosopher *p) {
    pthread_mutex_unlock(&forks[p->fork_left]);
    pthread_mutex_unlock(&forks[p->fork_right]);

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_YELLOW "            [%zu] released forks %zu and %zu\n" ANSI_RESET,
           p->id, p->fork_left, p->fork_right);
    pthread_mutex_unlock(&output_lock);
}

void *philosopher_thread(void *arg) {
    Philosopher *p = (Philosopher *)arg;
    while (!atomic_load(&stop_simulation)) {
        think(p);
        if (atomic_load(&stop_simulation)) break;
        acquire_forks_naive(p);   // sẽ block mãi khi deadlock
        eat(p);
        release_forks(p);
    }
    return NULL;
}

// ── Watchdog: phát hiện deadlock ─────────────────────────────────────────────
//
// Heuristic: nếu TẤT CẢ triết gia đều ở trạng thái HUNGRY trong > DEADLOCK_TIMEOUT_MS
// thì chắc chắn là deadlock (mỗi người đang hold 1 fork và block chờ fork kia).

void *watchdog_thread(void *arg) {
    (void)arg;
    while (!atomic_load(&stop_simulation)) {
        sleep_ms(200);

        long long now   = now_ms();
        int       stuck = 1;
        long long max_wait = 0;

        for (size_t i = 0; i < NUM_PHILOSOPHERS; i++) {
            if (atomic_load(&philosophers[i].state) != HUNGRY) {
                stuck = 0;
                break;
            }
            long long w = now - philosophers[i].hungry_start_ms;
            if (w > max_wait) max_wait = w;
        }

        if (stuck && max_wait > DEADLOCK_TIMEOUT_MS) {
            // In thông báo deadlock rồi thoát toàn bộ chương trình
            pthread_mutex_lock(&output_lock);
            printf("\n");
            printf("╔══════════════════════════════════════════════════════════╗\n" );
            printf("║              *** DEADLOCK DETECTED ***                   ║\n" );
            printf("╠══════════════════════════════════════════════════════════╣\n" );
            printf("║ All %d philosophers have been HUNGRY for %lldms           ║\n" ,
                   NUM_PHILOSOPHERS, max_wait);
            printf("║                                                          ║\n" );
            printf("║  Current state:                                          ║\n" );
            for (size_t i = 0; i < NUM_PHILOSOPHERS; i++) {
                long long w = now - philosophers[i].hungry_start_ms;
                printf( "║  P%zu: holds fork %-2zu, waits for fork %-2zu (waited %lldms)    ║\n" ,
                       philosophers[i].id,
                       philosophers[i].fork_left,
                       philosophers[i].fork_right,
                       w);
            }
            printf( "║                                                          ║\n" );
            printf( "║  Circular wait:                                          ║\n" );
            printf( "║  P0→fork1  P1→fork2  P2→fork3  P3→fork4  P4→fork0        ║\n" );
            printf( "║  → Circular wait → DEADLOCK (no one can proceed)         ║\n" );
            printf( "╚══════════════════════════════════════════════════════════╝\n" );
            fflush(stdout);
            pthread_mutex_unlock(&output_lock);

            exit(1);   // buộc thoát vì các thread đang block tại mutex_lock
        }
    }
    return NULL;
}

// ── Main ─────────────────────────────────────────────────────────────────────

int main(void) {
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        PCHECK(pthread_mutex_init(&forks[i], NULL));
    PCHECK(pthread_mutex_init(&output_lock, NULL));
    atomic_store(&stop_simulation, 0);

    unsigned int base_seed = (unsigned int)time(NULL);
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++) {
        // Fork trái = fork có cùng chỉ số với triết gia
        // Fork phải = fork của triết gia kế tiếp
        // (KHÔNG sắp xếp theo thứ tự — đây là điểm khác với resource_hierarchy.c)
        philosophers[i].id         = i;
        philosophers[i].fork_left  = i;
        philosophers[i].fork_right = (i + 1) % NUM_PHILOSOPHERS;
        philosophers[i].meals_eaten   = 0;
        philosophers[i].hungry_start_ms = 0;
        philosophers[i].rng_seed   = base_seed + (unsigned int)i;
        atomic_store(&philosophers[i].state, THINKING);
    }

    printf(ANSI_COLOR_MAGENTA "============================================================\n" ANSI_RESET);
    printf(ANSI_COLOR_MAGENTA "Dining Philosophers — NAIVE (no resource ordering)\n" ANSI_RESET);
    printf(ANSI_COLOR_MAGENTA "Deadlock watchdog threshold: %dms\n" ANSI_RESET, DEADLOCK_TIMEOUT_MS);
    printf(ANSI_COLOR_MAGENTA "============================================================\n" ANSI_RESET);
    printf("Fork acquisition order (intentionally wrong):\n");
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        printf("  P%zu: fork_left=%zu, fork_right=%zu\n",
               philosophers[i].id,
               philosophers[i].fork_left,
               philosophers[i].fork_right);
    printf("\n");

    pthread_t threads[NUM_PHILOSOPHERS];
    pthread_t watchdog;

    PCHECK(pthread_create(&watchdog, NULL, watchdog_thread, NULL));
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        PCHECK(pthread_create(&threads[i], NULL, philosopher_thread, &philosophers[i]));

    // Đợi — sẽ bị watchdog exit() trước khi đến đây nếu deadlock
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        pthread_join(threads[i], NULL);
    pthread_join(watchdog, NULL);

    return 0;
}
