#include "guards.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void require_pthread(int status, const char *operation)
{
    if (status != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(status));
        exit(EXIT_FAILURE);
    }
}

static void native_enter(Guard *g)
{
    require_pthread(pthread_mutex_lock(&g->native), "pthread_mutex_lock");
}

static void native_leave(Guard *g)
{
    require_pthread(pthread_mutex_unlock(&g->native), "pthread_mutex_unlock");
}

const Method pthread_method = {"pthread", native_enter, native_leave};
