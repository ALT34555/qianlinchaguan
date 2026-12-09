/* 世界水平与区块环绕原语 */
#ifndef QLCG_WORLD_COORDS_H
#define QLCG_WORLD_COORDS_H

#include "planet_macro.h"
#include <math.h>
#include <stdint.h>

/* 球面最短双精度位移 */
static inline double qlcg_world_dx_d(const MacroWorld *w, double dx) {
    return w && !qlcg_world_flat(w) && w->circumference > 0
        ? remainder(dx, w->circumference) : dx;
}

/* 球面最短单精度位移 */
static inline float qlcg_world_dx_f(const MacroWorld *w, float dx) {
    return w && !qlcg_world_flat(w) && w->circumference > 0
        ? remainderf(dx, w->circumference) : dx;
}

/* 规范双精度 X 到半周内 */
static inline double qlcg_world_wrap_x_d(const MacroWorld *w, double x) {
    if (w && !qlcg_world_flat(w) && w->circumference > 0) {
        double p = w->circumference;
        x -= floor(x / p + 0.5) * p;
    }
    return x;
}

/* 规范单精度 X 到半周内 */
static inline float qlcg_world_wrap_x_f(const MacroWorld *w, float x) {
    if (w && !qlcg_world_flat(w) && w->circumference > 0) {
        float p = w->circumference;
        x -= floorf(x / p + 0.5f) * p;
    }
    return x;
}

/* 双精度 X 环绕至参考点 */
static inline double qlcg_world_wrap_near_d(const MacroWorld *w, double x, double near_x) {
    return near_x + qlcg_world_dx_d(w, x - near_x);
}

/* 单精度 X 环绕至参考点 */
static inline float qlcg_world_wrap_near_f(const MacroWorld *w, float x, float near_x) {
    return near_x + qlcg_world_dx_f(w, x - near_x);
}

/* 球面最短区块位移 */
static inline int64_t qlcg_world_chunk_dx(const MacroWorld *w, int64_t dx) {
    if (w && !qlcg_world_flat(w) && w->equator_chunks > 0) {
        int64_t period = w->equator_chunks;
        dx %= period;
        if (dx > period / 2) dx -= period;
        else if (dx < -period / 2) dx += period;
    }
    return dx;
}

/* 球面最短区块位移 int */
static inline int qlcg_world_chunk_dx_i(const MacroWorld *w, int dx) {
    return (int)qlcg_world_chunk_dx(w, (int64_t)dx);
}

/* 规范区块 X 到周期内 */
static inline int qlcg_world_chunk_wrap_x(const MacroWorld *w, int cx) {
    if (!w || qlcg_world_flat(w)) return cx;
    int width = w->equator_chunks > 0
        ? w->equator_chunks : (int)lroundf(w->circumference / CHUNK_SIZE);
    if (width > 0) {
        cx %= width;
        if (cx < -width / 2) cx += width;
        if (cx >= width / 2) cx -= width;
    }
    return cx;
}

static inline float qlcg_macro_delta_x(const MacroWorld *w, float x, float origin) {
    float dx = qlcg_world_dx_f(w, x - origin);
    float period = 0;
    if (period > 0 && !qlcg_world_flat(w) && fabsf(dx) > period * .5f)
        dx = remainderf(dx, period);
    return dx;
}

static inline int64_t qlcg_chunk_delta_x(const MacroWorld *w,int64_t dx) {
    dx = qlcg_world_chunk_dx(w, dx); int period = 0;
    if (period>0 && !qlcg_world_flat(w)) {
        if (dx>period/2) dx-=period;
        else if (dx< -period/2) dx+=period;
    }
    return dx;
}

static inline int64_t qlcg_chunk_distance_sq(const MacroWorld *w,int ax,int az,int bx,int bz) {
    int64_t dx=qlcg_chunk_delta_x(w,(int64_t)ax-bx),dz=(int64_t)az-bz;
    return dx*dx+dz*dz;
}

static inline int wrap_col(int x, int cols) {
    int r = x % cols;
    return r < 0 ? r + cols : r;
}

#endif
