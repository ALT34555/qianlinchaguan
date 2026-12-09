/* 基础并发原语实现 */
#include "core/sync_util.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

_Static_assert(sizeof(INIT_ONCE) <= sizeof(uintptr_t), "INIT_ONCE must fit in QlcgOnce.state");

typedef struct {
    void (*fn)(void);
} QlcgOnceThunk;

static BOOL CALLBACK qlcg_once_cb(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once;
    (void)ctx;
    QlcgOnceThunk *thunk = (QlcgOnceThunk *)param;
    if (thunk && thunk->fn) thunk->fn();
    return TRUE;
}

void qlcg_once(QlcgOnce *once, void (*fn)(void)) {
    if (!once || !fn) return;
    QlcgOnceThunk thunk = { fn };
    InitOnceExecuteOnce((PINIT_ONCE)&once->state, qlcg_once_cb, &thunk, NULL);
}
#else
#include <pthread.h>

static pthread_mutex_t qlcg_once_mu = PTHREAD_MUTEX_INITIALIZER;

void qlcg_once(QlcgOnce *once, void (*fn)(void)) {
    if (!once || !fn) return;
    if (__atomic_load_n(&once->state, __ATOMIC_ACQUIRE) == 2u) return;
    pthread_mutex_lock(&qlcg_once_mu);
    if (__atomic_load_n(&once->state, __ATOMIC_RELAXED) != 2u) {
        fn();
        __atomic_store_n(&once->state, (uintptr_t)2u, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&qlcg_once_mu);
}
#endif
