#include "configuration.h"

#include <time.h>
#include <unistd.h>
#include <stdlib.h>

size_t randint(unsigned int *seed, size_t lo, size_t hi) {
    return lo + (size_t)(rand_r(seed) % (unsigned int)(hi - lo + 1));
}

long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

void sleep_ms(size_t ms) {
    usleep((useconds_t)(ms * 1000));
}
