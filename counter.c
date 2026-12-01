#include "guards.h"
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    const Method *method;
    Guard guard;
    pthread_barrier_t launch;
    uint64_t quota;
    uint64_t tally;
} Trial;

static void rendezvous(pthread_barrier_t *point)
{
    int status = pthread_barrier_wait(point);
    if (status != PTHREAD_BARRIER_SERIAL_THREAD)
        require_pthread(status, "pthread_barrier_wait");
}

static void *contribute(void *payload)
{
    Trial *trial = payload;
    rendezvous(&trial->launch);
    for (uint64_t left = trial->quota; left > 0; --left) {
        trial->method->enter(&trial->guard);
        ++trial->tally;
        trial->method->leave(&trial->guard);
    }
    return NULL;
}

static double seconds(clockid_t clock_id)
{
    struct timespec stamp;
    if (clock_gettime(clock_id, &stamp) < 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)stamp.tv_sec + (double)stamp.tv_nsec * 1e-9;
}

static bool measure(const Method *method, unsigned workers, uint64_t quota)
{
    Trial trial = {.method = method, .quota = quota};
    atomic_init(&trial.guard.word, 0);
    require_pthread(pthread_mutex_init(&trial.guard.native, NULL), "mutex init");
    require_pthread(pthread_barrier_init(&trial.launch, NULL, workers + 1), "barrier init");
    pthread_t *team = calloc(workers, sizeof(*team));
    if (team == NULL) {
        perror("calloc");
        exit(EXIT_FAILURE);
    }
    for (unsigned slot = 0; slot < workers; ++slot)
        require_pthread(pthread_create(&team[slot], NULL, contribute, &trial), "create");

    double wall_start = seconds(CLOCK_MONOTONIC);
    double cpu_start = seconds(CLOCK_PROCESS_CPUTIME_ID);
    rendezvous(&trial.launch);
    for (unsigned slot = 0; slot < workers; ++slot)
        require_pthread(pthread_join(team[slot], NULL), "join");
    double cpu = seconds(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;
    double wall = seconds(CLOCK_MONOTONIC) - wall_start;
    free(team);
    require_pthread(pthread_barrier_destroy(&trial.launch), "barrier destroy");
    require_pthread(pthread_mutex_destroy(&trial.guard.native), "mutex destroy");

    uint64_t target = workers * quota;
    bool matched = trial.tally == target;
    printf("%-7s threads=%u iterations=%" PRIu64 " result=%" PRIu64
           " expected=%" PRIu64 " wall_ms=%.3f cpu_ms=%.3f %s\n",
           method->name, workers, quota, trial.tally, target,
           wall * 1000, cpu * 1000, matched ? "OK" : "FAIL");
    return matched;
}

static uint64_t positive(const char *arg)
{
    if (!*arg || arg[strspn(arg, "0123456789")] != '\0')
        return 0;
    errno = 0;
    uintmax_t value = strtoumax(arg, NULL, 10);
    return errno || value > UINT64_MAX ? 0 : (uint64_t)value;
}

int main(int argc, char **argv)
{
    if (argc != 1 && argc != 4) {
        fprintf(stderr, "Usage: %s [all|pthread|futex|spin threads iterations]\n", argv[0]);
        return 2;
    }
    const char *selection = argc == 4 ? argv[1] : "all";
    uint64_t workers = argc == 4 ? positive(argv[2]) : 4;
    uint64_t quota = argc == 4 ? positive(argv[3]) : 100000;
    if (!workers || workers >= INT_MAX || !quota || quota > UINT64_MAX / workers) {
        fputs("Expected positive thread and iteration counts with a representable product.\n", stderr);
        return 2;
    }
    const Method *const methods[] = {&pthread_method, &futex_method, &spin_method};
    bool ran = false;
    bool passed = true;
    for (size_t i = 0; i < sizeof methods / sizeof methods[0]; ++i) {
        if (strcmp(selection, "all") == 0 || strcmp(selection, methods[i]->name) == 0) {
            ran = true;
            if (!measure(methods[i], (unsigned)workers, quota))
                passed = false;
        }
    }
    if (!ran) {
        fputs("Unknown method. Choose all, pthread, futex or spin.\n", stderr);
        return 2;
    }
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
