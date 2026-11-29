#ifndef QLCG_MESH_RAY_H
#define QLCG_MESH_RAY_H
#include "math_util.h"

static inline float qlcg_ray_mesh_face(const float *positions,const uint32_t *indices,int count,
                      const float origin[3],const float dir[3],float limit,int visible_side,int *triangle) {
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
        if (fabsf(det) < 1e-8f || (visible_side==0 && det<0) || (visible_side==1 && det>0)) continue;
        float u = qlcg_dot3(from_a, cross) / det;
        if (u < 0.0f || u > 1.0f) continue;
        qlcg_cross3(from_a, ab, side);
        float v = qlcg_dot3(dir, side) / det;
        if (v < 0.0f || u + v > 1.0f) continue;
        float t = qlcg_dot3(ac, side) / det;
        if (t >= 0.0f && t < limit) {
            limit = t;
            if (triangle) *triangle = i/3;
        }
    }
    return limit;
}

static inline float qlcg_ray_mesh_hit(const float *positions,const uint32_t *indices,int count,
                      const float origin[3],const float dir[3],float limit) {
    return qlcg_ray_mesh_face(positions,indices,count,origin,dir,limit,2,0);
}

static inline float qlcg_ray_box_distance(const float o[3],const float d[3],const float lo[3],const float hi[3]) {
    float enter=0,leave=INFINITY;
    for(int k=0;k<3;k++) {
        if(fabsf(d[k])<1e-6f) {
            if(o[k]<lo[k] || o[k]>hi[k]) return INFINITY;
        } else {
            float a=(lo[k]-o[k])/d[k],b=(hi[k]-o[k])/d[k];
            enter=fmaxf(enter,fminf(a,b));leave=fminf(leave,fmaxf(a,b));
        }
    }
    return enter<=leave?enter:INFINITY;
}

#endif
