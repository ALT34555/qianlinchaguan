#ifndef QLCG_MESH_RAY_H
#define QLCG_MESH_RAY_H
#include "math_util.h"

static inline float qlcg_ray_mesh_hit(const float *positions,const uint32_t *indices,int count,
                      const float origin[3],const float dir[3],float limit) {
    for (int i = 0; i < count; i += 3) {
        const float *a = positions + 3 * indices[i];
        const float *b = positions + 3 * indices[i + 1];
        const float *c = positions + 3 * indices[i + 2];
        float ab[3], ac[3], from_a[3], cross[3], side[3];
        for (int axis = 0; axis < 3; axis++) {
            ab[axis] = b[axis] - a[axis];
            ac[axis] = c[axis] - a[axis];
            from_a[axis] = origin[axis] - a[axis];
        }
        qlcg_cross3(dir, ac, cross);
        float det = qlcg_dot3(ab, cross);
        if (fabsf(det) < 1e-8f) continue;
        float u = qlcg_dot3(from_a, cross) / det;
        if (u < 0.0f || u > 1.0f) continue;
        qlcg_cross3(from_a, ab, side);
        float v = qlcg_dot3(dir, side) / det;
        if (v < 0.0f || u + v > 1.0f) continue;
        float t = qlcg_dot3(ac, side) / det;
        if (t >= 0.0f && t < limit) limit = t;
    }
    return limit;
}

#endif
