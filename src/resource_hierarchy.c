#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <stdint.h>
#include <stdatomic.h>
#include <util/color.h>
#include <util/configuration.h>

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

// SHARED STATE
pthread_mutex_t forks[NUM_PHILOSOPHERS];
pthread_mutex_t output_lock;
atomic_bool stop_simulation;

Philosopher philosophers[NUM_PHILOSOPHERS];

// PHILOSOPHER LIFECYCLE
void think(Philosopher *p)
{
    size_t ms = randint(&p->rng_seed, THINKING_MIN_MS, THINKING_MAX_MS);

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_RED "\033[1;31m[%zu] thinking for %zums\n" ANSI_RESET, p->id, ms);
    fflush(stdout);
    pthread_mutex_unlock(&output_lock);

    sleep_ms(ms);
}

void acquire_forks(Philosopher *p)
{
    p->hungry_start_ms = now_ms();

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_BLUE "[%zu] HUNGRY - needs forks %zu and %zu\n" ANSI_RESET,
           p->id, p->fork_left, p->fork_right);
    pthread_mutex_unlock(&output_lock);

    pthread_mutex_lock(&forks[p->fork_left]);
    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_CYAN"    [%zu] acquired fork %zu\n" ANSI_RESET, p->id, p->fork_left);
    pthread_mutex_unlock(&output_lock);
    
    pthread_mutex_lock(&forks[p->fork_right]);
    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_CYAN"    [%zu] acquired fork %zu\n" ANSI_RESET, p->id, p->fork_right);
    pthread_mutex_unlock(&output_lock);
}

void eat(Philosopher *p)
{
    long long wait = now_ms() - p->hungry_start_ms;
    size_t ms = randint(&p->rng_seed, EATING_MIN_MS, EATING_MAX_MS);

    p->total_wait_ms += (size_t)wait;
    p->meals_eaten++;

    pthread_mutex_lock(&output_lock);
    printf(ANSI_COLOR_GREEN "        [%zu] EATING for %zums (waited %lldms)\n" ANSI_RESET,
           p->id, ms, wait);
    pthread_mutex_unlock(&output_lock);

    sleep_ms(ms);
}

void release_forks(Philosopher *p)
{
    pthread_mutex_unlock(&forks[p->fork_left]);
    pthread_mutex_unlock(&forks[p->fork_right]);

    pthread_mutex_lock(&output_lock);
    printf("            [%zu] released forks %zu and %zu\n",
           p->id, p->fork_left, p->fork_right);
    pthread_mutex_unlock(&output_lock);
}

void *act(void *arg)
{
    Philosopher *p = (Philosopher *)arg;
    while (!atomic_load(&stop_simulation))
    {
        think(p);
        acquire_forks(p);
        eat(p);
        release_forks(p);
    }
    return NULL;
}

// RESULTS
void print_separator(char c, int n)
{
    for (int i = 0; i < n; i++)
        putchar(c);
    putchar('\n');
}

void print_results(void)
{
    size_t total_meals = 0, total_wait = 0;
    size_t max_meals = 0, min_meals = SIZE_MAX;

    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
    {
        total_meals += philosophers[i].meals_eaten;
        total_wait += philosophers[i].total_wait_ms;
        if (philosophers[i].meals_eaten > max_meals)
            max_meals = philosophers[i].meals_eaten;
        if (philosophers[i].meals_eaten < min_meals)
            min_meals = philosophers[i].meals_eaten;
    }

    printf("\n\n");
    print_separator('=', 70);
    printf("SIMULATION RESULTS\n");
    print_separator('=', 70);
    printf("\n");
    printf("%-15s %-15s %-20s %-15s\n",
           "Philosopher", "Meals Eaten", "Total Wait (ms)", "Avg Wait (ms)");
    print_separator('-', 70);

    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
    {
        Philosopher *p = &philosophers[i];
        double avg = p->meals_eaten > 0
                         ? (double)p->total_wait_ms / (double)p->meals_eaten
                         : 0.0;
        printf("%-15zu %-15zu %-20zu %.2f\n",
               p->id, p->meals_eaten, p->total_wait_ms, avg);
    }

    print_separator('-', 70);
    double global_avg = total_meals > 0
                            ? (double)total_wait / (double)total_meals
                            : 0.0;
    printf("TOTAL MEALS: %zu | Average Wait: %.2fms\n\n", total_meals, global_avg);
    printf("Throughput: %.2f meals/second\n",
           (double)total_meals / (double)SIMULATION_DURATION_SEC);
    printf("Fairness (Max-Min): %zu - %zu = %zu\n",
           max_meals, min_meals, max_meals - min_meals);
    print_separator('=', 70);
}

// MAIN
int main()
{
    // Init shared state
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        PCHECK(pthread_mutex_init(&forks[i], NULL));
    PCHECK(pthread_mutex_init(&output_lock, NULL));
    atomic_store(&stop_simulation, 0);

    // Init philosophers
    unsigned int base_seed = (unsigned int)time(NULL);
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
    {
        size_t left = i;
        size_t right = (i + 1) % NUM_PHILOSOPHERS;
        philosophers[i].id = i;
        philosophers[i].fork_left = left < right ? left : right;
        philosophers[i].fork_right = left > right ? left : right;
        philosophers[i].left = (i + NUM_PHILOSOPHERS - 1) % NUM_PHILOSOPHERS;
        philosophers[i].right = (i + 1) % NUM_PHILOSOPHERS;
        philosophers[i].meals_eaten = 0;
        philosophers[i].total_wait_ms = 0;
        philosophers[i].hungry_start_ms = 0;
        philosophers[i].rng_seed = base_seed + (unsigned int)i;
        atomic_store(&philosophers[i].state, THINKING);
    }

    printf("========================================\n");
    printf("Dining Philosophers Problem Simulation\n");
    printf("Solution: Resource Hierarchy\n");
    printf("Base random seed : %u\n", base_seed);
    printf("========================================\n");
    printf("Philosophers: %d\n", NUM_PHILOSOPHERS);
    printf("Duration: %d seconds\n", SIMULATION_DURATION_SEC);
    printf("Starting...\n\n");

    // Spawn threadss
    pthread_t threads[NUM_PHILOSOPHERS];
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        PCHECK(pthread_create(&threads[i], NULL, act, &philosophers[i]));

    // Run for specified duration
    sleep(SIMULATION_DURATION_SEC);

    // Signal stop and wait
    atomic_store(&stop_simulation, 1);
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        pthread_join(threads[i], NULL);

    print_results();

    // Cleanup
    for (size_t i = 0; i < NUM_PHILOSOPHERS; i++)
        pthread_mutex_destroy(&forks[i]);
    pthread_mutex_destroy(&output_lock);

    return 0;
}
