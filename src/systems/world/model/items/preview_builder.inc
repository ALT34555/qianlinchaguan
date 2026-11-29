#ifndef QLCG_ITEM_PREVIEW_BUILDER_INC
#define QLCG_ITEM_PREVIEW_BUILDER_INC

#include "core/math_util.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { PV_MAX_VERTS = 1024 };

typedef struct {
    float positions[PV_MAX_VERTS * 3];
    float normals[PV_MAX_VERTS * 3];
    unsigned char colors[PV_MAX_VERTS * 3];
    uint32_t indices[PV_MAX_VERTS];
    int vcount;
    float grip[3];
    int has_grip;
} PvMesh;

typedef struct { float x, y; } PvPt2;

static const float pv_oak[3]      = {.46f, .26f, .14f};
static const float pv_dark_wood[3]= {.28f, .16f, .09f};
static const float pv_bamboo[3]   = {.68f, .55f, .31f};
static const float pv_bark[3]     = {.35f, .23f, .14f};
static const float pv_bark_dark[3]= {.24f, .16f, .10f};
static const float pv_bark_pale[3]= {.49f, .38f, .26f};
static const float pv_leather[3]  = {.27f, .14f, .085f};
static const float pv_brass[3]    = {.77f, .56f, .26f};
static const float pv_iron[3]     = {.42f, .46f, .48f};
static const float pv_cast_iron[3]= {.22f, .23f, .25f};
static const float pv_steel[3]    = {.62f, .67f, .70f};
static const float pv_edge[3]     = {.81f, .86f, .88f};
static const float pv_straw[3]    = {.76f, .63f, .32f};
static const float pv_cord_red[3] = {.66f, .21f, .16f};
static const float pv_leaf[3]     = {.36f, .54f, .22f};

static unsigned char pv_chan(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return (unsigned char)lroundf(v * 255.0f);
}

static void pv_tri(PvMesh *m, const float a[3], const float b[3], const float c[3], const float color[3]) {
    if (m->vcount + 3 > PV_MAX_VERTS) return;
    float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float ac[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    float n[3];
    qlcg_cross3(ab, ac, n);
    float len = sqrtf(n[0]*n[0] + n[1]*n[1] + n[2]*n[2]);
    if (len > 1e-8f) { n[0] /= len; n[1] /= len; n[2] /= len; }
    else { n[0] = 0; n[1] = 1; n[2] = 0; }
    float sun = 0.34f * n[0] + 0.84f * n[1] + 0.42f * n[2];
    float shade = 0.72f + 0.28f * (sun > 0.0f ? sun : 0.0f);
    const float *pts[3] = {a, b, c};
    for (int k = 0; k < 3; ++k) {
        int idx = m->vcount++;
        m->indices[idx] = (uint32_t)idx;
        for (int axis = 0; axis < 3; ++axis) {
            m->positions[idx * 3 + axis] = pts[k][axis];
            m->normals[idx * 3 + axis] = n[axis];
            m->colors[idx * 3 + axis] = pv_chan(color[axis] * shade);
        }
    }
}

static void pv_quad(PvMesh *m, const float a[3], const float b[3], const float c[3], const float d[3], const float color[3]) {
    pv_tri(m, a, b, c, color);
    pv_tri(m, a, c, d, color);
}

static void pv_box(PvMesh *m, float cx, float cy, float cz, float sx, float sy, float sz, const float color[3]) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    float p000[3] = {cx - hx, cy - hy, cz - hz};
    float p100[3] = {cx + hx, cy - hy, cz - hz};
    float p010[3] = {cx - hx, cy + hy, cz - hz};
    float p110[3] = {cx + hx, cy + hy, cz - hz};
    float p001[3] = {cx - hx, cy - hy, cz + hz};
    float p101[3] = {cx + hx, cy - hy, cz + hz};
    float p011[3] = {cx - hx, cy + hy, cz + hz};
    float p111[3] = {cx + hx, cy + hy, cz + hz};
    pv_quad(m, p001, p101, p111, p011, color);
    pv_quad(m, p100, p000, p010, p110, color);
    pv_quad(m, p101, p100, p110, p111, color);
    pv_quad(m, p000, p001, p011, p010, color);
    pv_quad(m, p011, p111, p110, p010, color);
    pv_quad(m, p000, p100, p101, p001, color);
}

static void pv_prism_z(PvMesh *m, const PvPt2 *pts, int count, float cz, float depth, const float color[3]) {
    if (count < 3 || count > 16) return;
    float area = 0.0f;
    for (int i = 0; i < count; ++i) {
        PvPt2 a = pts[i], b = pts[(i + 1) % count];
        area += a.x * b.y - b.x * a.y;
    }
    PvPt2 ccw[16];
    for (int i = 0; i < count; ++i) ccw[i] = area >= 0.0f ? pts[i] : pts[count - 1 - i];
    float fz = cz + depth * 0.5f, bz = cz - depth * 0.5f;
    for (int i = 1; i + 1 < count; ++i) {
        float fa[3] = {ccw[0].x, ccw[0].y, fz};
        float fb[3] = {ccw[i].x, ccw[i].y, fz};
        float fc[3] = {ccw[i + 1].x, ccw[i + 1].y, fz};
        float ba[3] = {ccw[0].x, ccw[0].y, bz};
        float bb[3] = {ccw[i].x, ccw[i].y, bz};
        float bc[3] = {ccw[i + 1].x, ccw[i + 1].y, bz};
        pv_tri(m, fa, fb, fc, color);
        pv_tri(m, ba, bc, bb, color);
    }
    for (int i = 0; i < count; ++i) {
        PvPt2 a = ccw[i], b = ccw[(i + 1) % count];
        float fa[3] = {a.x, a.y, fz}, fb[3] = {b.x, b.y, fz};
        float ba[3] = {a.x, a.y, bz}, bb[3] = {b.x, b.y, bz};
        pv_quad(m, fa, ba, bb, fb, color);
    }
}

static void pv_prism_y(PvMesh *m, const PvPt2 *xz_pts, int count, float y0, float y1, const float color[3]) {
    if (count < 3 || count > 16) return;
    float area = 0.0f;
    for (int i = 0; i < count; ++i) {
        PvPt2 a = xz_pts[i], b = xz_pts[(i + 1) % count];
        area += a.x * b.y - b.x * a.y;
    }
    PvPt2 ccw[16];
    for (int i = 0; i < count; ++i) ccw[i] = area >= 0.0f ? xz_pts[i] : xz_pts[count - 1 - i];
    for (int i = 1; i + 1 < count; ++i) {
        float ta[3] = {ccw[0].x, y1, ccw[0].y};
        float tb[3] = {ccw[i].x, y1, ccw[i].y};
        float tc[3] = {ccw[i + 1].x, y1, ccw[i + 1].y};
        float ba[3] = {ccw[0].x, y0, ccw[0].y};
        float bb[3] = {ccw[i].x, y0, ccw[i].y};
        float bc[3] = {ccw[i + 1].x, y0, ccw[i + 1].y};
        pv_tri(m, ta, tc, tb, color);
        pv_tri(m, ba, bb, bc, color);
    }
    for (int i = 0; i < count; ++i) {
        PvPt2 a = ccw[i], b = ccw[(i + 1) % count];
        float ta[3] = {a.x, y1, a.y}, tb[3] = {b.x, y1, b.y};
        float ba[3] = {a.x, y0, a.y}, bb[3] = {b.x, y0, b.y};
        pv_quad(m, ba, ta, tb, bb, color);
    }
}

static void pv_tube_seg(PvMesh *m, const float a[3], float ra, const float b[3], float rb,
                        int segs, int cap_a, int cap_b, const float color[3]) {
    if (segs < 3 || segs > 16) return;
    float dir[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float len = sqrtf(dir[0]*dir[0] + dir[1]*dir[1] + dir[2]*dir[2]);
    if (len < 1e-6f) return;
    dir[0] /= len; dir[1] /= len; dir[2] /= len;
    float ref[3] = {fabsf(dir[1]) < 0.9f ? 0.0f : 1.0f, fabsf(dir[1]) < 0.9f ? 1.0f : 0.0f, 0.0f};
    float u[3], v[3];
    qlcg_cross3(dir, ref, u);
    qlcg_vec3_norm(u, u + 1, u + 2);
    qlcg_cross3(dir, u, v);
    float ring_a[16][3], ring_b[16][3];
    for (int i = 0; i < segs; ++i) {
        float ang = (float)i * (2.0f * 3.14159265f / (float)segs);
        float ca = cosf(ang), sa = sinf(ang);
        for (int axis = 0; axis < 3; ++axis) {
            float off = u[axis] * ca + v[axis] * sa;
            ring_a[i][axis] = a[axis] + off * ra;
            ring_b[i][axis] = b[axis] + off * rb;
        }
    }
    for (int i = 0; i < segs; ++i) {
        int next = (i + 1) % segs;
        pv_quad(m, ring_a[i], ring_a[next], ring_b[next], ring_b[i], color);
    }
    if (cap_a) {
        for (int i = 1; i + 1 < segs; ++i) pv_tri(m, ring_a[0], ring_a[i + 1], ring_a[i], color);
    }
    if (cap_b) {
        for (int i = 1; i + 1 < segs; ++i) pv_tri(m, ring_b[0], ring_b[i], ring_b[i + 1], color);
    }
}

static void pv_vessel(PvMesh *m, float cx, float cy, float cz, float r_bot, float r_top,
                      float height, float wall, int segs, const float color_out[3], const float color_in[3]) {
    if (segs < 3 || segs > 16) return;
    float ob[16][3], ot[16][3], it[16][3], ib[16][3];
    float r_ib = r_bot - wall;
    if (r_ib < 0.015f) r_ib = 0.015f;
    float r_it = r_top - wall;
    if (r_it < r_ib) r_it = r_ib;
    for (int i = 0; i < segs; ++i) {
        float ang = (float)i * (2.0f * 3.14159265f / (float)segs);
        float ca = cosf(ang), sa = sinf(ang);
        ob[i][0] = cx + ca * r_bot; ob[i][1] = cy;          ob[i][2] = cz + sa * r_bot;
        ot[i][0] = cx + ca * r_top; ot[i][1] = cy + height; ot[i][2] = cz + sa * r_top;
        it[i][0] = cx + ca * r_it;  it[i][1] = cy + height; it[i][2] = cz + sa * r_it;
        ib[i][0] = cx + ca * r_ib;  ib[i][1] = cy + wall;   ib[i][2] = cz + sa * r_ib;
    }
    for (int i = 0; i < segs; ++i) {
        int next = (i + 1) % segs;
        pv_quad(m, ob[i], ot[i], ot[next], ob[next], color_out);
        pv_quad(m, ot[i], it[i], it[next], ot[next], color_out);
        pv_quad(m, it[i], ib[i], ib[next], it[next], color_in);
    }
    for (int i = 1; i + 1 < segs; ++i) {
        pv_tri(m, ob[0], ob[i], ob[i + 1], color_out);
        pv_tri(m, ib[0], ib[i + 1], ib[i], color_in);
    }
}

#endif
