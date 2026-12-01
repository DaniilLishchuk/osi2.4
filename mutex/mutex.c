#include "guards.h"
#include <errno.h>
#include <linux/futex.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <unistd.h>

_Static_assert(sizeof(atomic_uint) == 4 && ATOMIC_INT_LOCK_FREE == 2,
               "Linux futex needs a lock-free 32-bit word");

static void sleeping_enter(Guard *g)
{
    if (claim(g))
        return;

    while (atomic_exchange_explicit(&g->word, MAY_HAVE_WAITERS,
                                    memory_order_acquire) != AVAILABLE) {
        long rc = syscall(SYS_futex, &g->word, FUTEX_WAIT_PRIVATE,
                          MAY_HAVE_WAITERS, NULL, NULL, 0);
        if (rc < 0 && errno != EAGAIN && errno != EINTR) {
            perror("futex wait");
            exit(EXIT_FAILURE);
        }
    }
}

static void sleeping_leave(Guard *g)
{
    unsigned before = atomic_exchange_explicit(&g->word, AVAILABLE,
                                               memory_order_release);
    if (before == MAY_HAVE_WAITERS &&
        syscall(SYS_futex, &g->word, FUTEX_WAKE_PRIVATE, 1, NULL, NULL, 0) < 0) {
        perror("futex wake");
        exit(EXIT_FAILURE);
    }
}

const Method futex_method = {"futex", sleeping_enter, sleeping_leave};
