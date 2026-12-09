#include "world_gen_progress.h"
#include "core/math_util.h"
#include <stddef.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static _Thread_local QlcgGenProgress *tls_progress;

static void atomic_store_long(volatile long *dst, long val) {
#ifdef _WIN32
    InterlockedExchange(dst, val);
#else
    __atomic_store_n(dst, val, __ATOMIC_RELEASE);
#endif
}

static long atomic_load_long(const volatile long *src) {
#ifdef _WIN32
    return InterlockedCompareExchange((volatile long *)src, 0, 0);
#else
    return __atomic_load_n(src, __ATOMIC_ACQUIRE);
#endif
}

void qlcg_gen_progress_init(QlcgGenProgress *p) {
    if (!p) return;
    p->stage = QLCG_GEN_STAGE_NONE;
    p->permille = 0;
    p->range_lo = 0;
    p->range_hi = 1000;
    p->sub_lo = 0;
    p->sub_hi = 1000;
}

void qlcg_gen_progress_bind(QlcgGenProgress *p) {
    tls_progress = p;
}

void qlcg_gen_progress_span(int lo, int hi) {
    if (!tls_progress) return;
    lo = qlcg_clampi(lo, 0, 1000);
    hi = qlcg_clampi(hi, 0, 1000);
    if (hi < lo) hi = lo;
    tls_progress->range_lo = lo;
    tls_progress->range_hi = hi;
    tls_progress->sub_lo = 0;
    tls_progress->sub_hi = 1000;
}

void qlcg_gen_progress_subspan(int lo, int hi) {
    if (!tls_progress) return;
    lo = qlcg_clampi(lo, 0, 1000);
    hi = qlcg_clampi(hi, 0, 1000);
    if (hi < lo) hi = lo;
    tls_progress->sub_lo = lo;
    tls_progress->sub_hi = hi;
}

void qlcg_gen_progress_report(QlcgGenStage stage, int permille) {
    QlcgGenProgress *p = tls_progress;
    if (!p) return;
    permille = qlcg_clampi(permille, 0, 1000);
    int sub = p->sub_lo + (int)((long long)(p->sub_hi - p->sub_lo) * permille / 1000);
    int val = p->range_lo + (int)((long long)(p->range_hi - p->range_lo) * sub / 1000);
    val = qlcg_clampi(val, 0, 1000);
    atomic_store_long(&p->stage, (long)stage);
    atomic_store_long(&p->permille, (long)val);
}

void qlcg_gen_progress_read(const QlcgGenProgress *p, QlcgGenStage *stage, float *fraction) {
    if (!p) {
        if (stage) *stage = QLCG_GEN_STAGE_NONE;
        if (fraction) *fraction = 0.0f;
        return;
    }
    long st = atomic_load_long(&p->stage);
    long pm = atomic_load_long(&p->permille);
    if (stage) *stage = (QlcgGenStage)st;
    if (fraction) *fraction = (float)qlcg_clampi((int)pm, 0, 1000) / 1000.0f;
}
