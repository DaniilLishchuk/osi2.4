#ifndef COUNTER_GUARDS_H
#define COUNTER_GUARDS_H
#include <pthread.h>
#include <stdatomic.h>

typedef struct {
    pthread_mutex_t native;
    _Alignas(4) atomic_uint word;
} Guard;

typedef struct {
    const char *name;
    void (*enter)(Guard *);
    void (*leave)(Guard *);
} Method;

enum { AVAILABLE, HELD, MAY_HAVE_WAITERS };

static inline int claim(Guard *g)
{
    unsigned seen = AVAILABLE;
    return atomic_compare_exchange_strong_explicit(&g->word, &seen, HELD,
                memory_order_acquire, memory_order_relaxed);
}

extern const Method pthread_method;
extern const Method futex_method;
extern const Method spin_method;
void require_pthread(int status, const char *operation);
#endif
