/* 基础并发原语：一次初始化与 32 位原子加法 */
#ifndef QLCG_SYNC_UTIL_H
#define QLCG_SYNC_UTIL_H

#include <stdint.h>
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

typedef struct {
    uintptr_t state;
} QlcgOnce;

#define QLCG_ONCE_INIT {0}

void qlcg_once(QlcgOnce *once, void (*fn)(void));

static inline int qlcg_atomic_fetch_add_i32(volatile int32_t *p, int32_t delta) {
#if defined(_MSC_VER) && !defined(__clang__)
    return (int)_InterlockedExchangeAdd((volatile long *)p, (long)delta);
#else
    return (int)__atomic_fetch_add(p, delta, __ATOMIC_RELAXED);
#endif
}

#endif /* QLCG_SYNC_UTIL_H */
