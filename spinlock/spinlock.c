#include "guards.h"
#include <immintrin.h>

static void polling_enter(Guard *g)
{
    while (!claim(g)) {
        while (atomic_load_explicit(&g->word, memory_order_relaxed) != AVAILABLE)
            _mm_pause();
    }
}

static void polling_leave(Guard *g)
{
    atomic_store_explicit(&g->word, AVAILABLE, memory_order_release);
}

const Method spin_method = {"spin", polling_enter, polling_leave};
