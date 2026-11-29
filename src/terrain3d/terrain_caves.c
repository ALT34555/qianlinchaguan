#include "terrain_caves.h"
#include "../systems/world/world_caves.h"
#include "../systems/world/cave_works_internal.h"
#include "../systems/world/model/rocks/cliffs/cliff_rock.h"
#include "../core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SN_NX = 35, SN_NZ = 35, SN_NCX = 34, SN_NCZ = 34, SN_BAND_HEIGHT = 4 };

static float sample_air_local(const RegionData *reg, float lx, float y, float lz, float h) {
    float cav = qlcg_cave_cavity_at(reg, lx, y, lz, NULL);
    return isfinite(h) ? fmaxf(y - h, cav) : cav;
}

static bool emit_tri_oriented(TerrainCaveMesh *mesh, TerrainVert a, TerrainVert b,
                              TerrainVert c, const float avg_n[3]) {
    float ax = b.x - a.x, ay = b.y - a.y, az = b.z - a.z;
    float bx = c.x - a.x, by = c.y - a.y, bz = c.z - a.z;
    float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
    float area2 = nx * nx + ny * ny + nz * nz;
    if (area2 <= 1e-12f) return true;
    if (nx * avg_n[0] + ny * avg_n[1] + nz * avg_n[2] < 0.0f) {
        TerrainVert tmp = b;
        b = c;
        c = tmp;
    }
    if (mesh->count + 3 > mesh->capacity) {
        int cap = mesh->capacity ? mesh->capacity * 2 : 2048;
        TerrainVert *v = realloc(mesh->vertices, (size_t)cap * sizeof(*v));
        if (!v) return false;
        mesh->vertices = v;
        mesh->capacity = cap;
    }
    mesh->vertices[mesh->count++] = a;
    mesh->vertices[mesh->count++] = b;
    mesh->vertices[mesh->count++] = c;
    return true;
}

static bool emit_quad(TerrainCaveMesh *mesh, TerrainVert a, TerrainVert b,
                      TerrainVert c, TerrainVert d) {
    float avg_n[3] = {
        a.nx + b.nx + c.nx + d.nx,
        a.ny + b.ny + c.ny + d.ny,
        a.nz + b.nz + c.nz + d.nz
    };
    return emit_tri_oriented(mesh, a, b, c, avg_n) &&
           emit_tri_oriented(mesh, a, c, d, avg_n);
}

static void build_cutout_ebo(uint32_t *indices, int *count, bool *has_cutout,
                             const QlcgChunkCaves *cc) {
    *count = 0;
    *has_cutout = false;
    if (!cc || !cc->has_cutout || !indices) return;
    *has_cutout = true;
    int ip = 0;
    for (int z = 0; z < CHUNK_CELLS; z++) {
        for (int x = 0; x < CHUNK_CELLS; x++) {
            uint8_t mask = cc->portal_cutout[z * CHUNK_CELLS + x];
            uint32_t a = (uint32_t)z * (CHUNK_CELLS + 1) + (uint32_t)x;
            uint32_t b = a + CHUNK_CELLS + 1;
            if (!(mask & 1u)) {
                indices[ip++] = a;
                indices[ip++] = b;
                indices[ip++] = a + 1;
            }
            if (!(mask & 2u)) {
                indices[ip++] = a + 1;
                indices[ip++] = b;
                indices[ip++] = b + 1;
            }
        }
    }
    *count = ip;
}

static void sample_surface_attr(const RegionData *reg, const TerrainVert *tv,
                                float lx, float lz, float out_rgb[3], float out_paint[4]) {
    out_rgb[0] = 0.50f; out_rgb[1] = 0.48f; out_rgb[2] = 0.45f;
    out_paint[0] = 0.0f; out_paint[1] = 0.0f; out_paint[2] = 255.0f; out_paint[3] = 0.0f;
    if (tv) {
        float u = qlcg_clampf((lx + 16.0f) * 0.5f, 0.0f, (float)CHUNK_CELLS);
        float v = qlcg_clampf((lz + 16.0f) * 0.5f, 0.0f, (float)CHUNK_CELLS);
        int ix = qlcg_clampi((int)floorf(u), 0, CHUNK_CELLS - 1);
        int iz = qlcg_clampi((int)floorf(v), 0, CHUNK_CELLS - 1);
        float fx = u - (float)ix, fz = v - (float)iz;
        int stride = CHUNK_CELLS + 1;
        const TerrainVert *c[4] = {
            &tv[iz * stride + ix], &tv[iz * stride + ix + 1],
            &tv[(iz + 1) * stride + ix], &tv[(iz + 1) * stride + ix + 1]
        };
        float diagonal = fmaxf(0.0f, fx + fz - 1.0f);
        float wt[4] = {1.0f-fx-fz+diagonal, fx-diagonal, fz-diagonal, diagonal};
        out_rgb[0] = out_rgb[1] = out_rgb[2] = 0.0f;
        out_paint[0] = out_paint[1] = out_paint[2] = out_paint[3] = 0.0f;
        for (int k = 0; k < 4; k++) {
            out_rgb[0] += c[k]->r * wt[k];
            out_rgb[1] += c[k]->g * wt[k];
            out_rgb[2] += c[k]->b * wt[k];
            for (int m = 0; m < 4; m++) out_paint[m] += (float)c[k]->paint[m] * wt[k];
        }
    } else if (reg->colors) {
        int gx = qlcg_clampi((int)lroundf((lx + 18.0f) * 0.5f), 0, reg->width - 1);
        int gz = qlcg_clampi((int)lroundf((lz + 18.0f) * 0.5f), 0, reg->height - 1);
        const uint8_t *col = reg->colors + (gz * reg->width + gx) * 3;
        out_rgb[0] = col[0] / 255.0f;
        out_rgb[1] = col[1] / 255.0f;
        out_rgb[2] = col[2] / 255.0f;
    }
}

static TerrainVert make_cave_vertex(const RegionData *reg, const MacroWorld *w,
                                    const TerrainVert *surface_tv,
                                    float lx, float vy, float lz, double ox, double oz) {
    static const float ROCK_BODY[CLIFF_COLOR_COUNT][3] = {
        {0.345f, 0.435f, 0.467f}, {0.506f, 0.529f, 0.553f}, {0.549f, 0.510f, 0.467f},
        {0.757f, 0.784f, 0.804f}, {0.788f, 0.733f, 0.631f}, {0.227f, 0.235f, 0.251f}
    };
    static const float ROCK_BAND[CLIFF_COLOR_COUNT][3] = {
        {0.239f, 0.325f, 0.365f}, {0.380f, 0.412f, 0.443f}, {0.424f, 0.384f, 0.345f},
        {0.580f, 0.624f, 0.659f}, {0.643f, 0.588f, 0.498f}, {0.141f, 0.153f, 0.169f}
    };
    float sky;
    float cov = qlcg_cave_cavity_at(reg, lx, vy, lz, &sky);
    float h = qlcg_region_height_at(reg, lx, lz);
    float surface = 0.0f;
    if (isfinite(h)) {
        surface = qlcg_smoothf(-0.06f,-0.60f,cov) * qlcg_smoothf(-0.8f,-0.15f,vy-h);
        vy = qlcg_lerpf(vy,h,surface);
    }
    sky = qlcg_lerpf(sky,1.0f,surface);

    const float eps = 0.25f;
    float nx = sample_air_local(reg, lx + eps, vy, lz, qlcg_region_height_at(reg, lx + eps, lz)) -
               sample_air_local(reg, lx - eps, vy, lz, qlcg_region_height_at(reg, lx - eps, lz));
    float ny = sample_air_local(reg, lx, vy + eps, lz, h) - sample_air_local(reg, lx, vy - eps, lz, h);
    float nz = sample_air_local(reg, lx, vy, lz + eps, qlcg_region_height_at(reg, lx, lz + eps)) -
               sample_air_local(reg, lx, vy, lz - eps, qlcg_region_height_at(reg, lx, lz - eps));
    qlcg_vec3_norm(&nx, &ny, &nz);

    float surf_rgb[3], surf_paint[4];
    sample_surface_attr(reg, surface_tv, lx, lz, surf_rgb, surf_paint);
    CliffRockColor cc = qlcg_cliff_color_at(w, (double)reg->center_x + lx, (double)reg->center_z + lz);
    float wx = reg->center_x + lx, wz = reg->center_z + lz;
    float strata = 0.5f + 0.5f * qlcg_noise3(wx * 0.14f, vy * 0.42f, wz * 0.14f,
                                             (w ? w->opt.seed : 1u) ^ 0x73747261u);
    float tone = 0.25f * surf_rgb[0] + 0.55f * surf_rgb[1] + 0.20f * surf_rgb[2];
    float shade = 0.84f + 0.22f * qlcg_clampf(tone, 0.2f, 1.0f);
    float rim = qlcg_smoothf(-0.35f, 0.30f, cov);

    TerrainVert v = {0};
    v.x = (float)(ox + lx);
    v.y = vy;
    v.z = (float)(oz + lz);
    v.nx = nx;
    v.ny = ny;
    v.nz = nz;
    float r_rock = qlcg_lerpf(ROCK_BAND[cc][0], ROCK_BODY[cc][0], strata) * shade;
    float g_rock = qlcg_lerpf(ROCK_BAND[cc][1], ROCK_BODY[cc][1], strata) * shade;
    float b_rock = qlcg_lerpf(ROCK_BAND[cc][2], ROCK_BODY[cc][2], strata) * shade;
    v.r = qlcg_lerpf(surf_rgb[0], r_rock, rim);
    v.g = qlcg_lerpf(surf_rgb[1], g_rock, rim);
    v.b = qlcg_lerpf(surf_rgb[2], b_rock, rim);
    float rock_w[4] = {0.0f, 0.0f, 255.0f, 0.0f};
    for (int k = 0; k < 4; k++)
        v.paint[k] = (uint8_t)qlcg_clampi((int)lroundf(qlcg_lerpf(surf_paint[k], rock_w[k], rim)), 0, 255);
    v.farm[0] = 0;
    v.farm[1] = (uint8_t)qlcg_clampi((int)lroundf(qlcg_clampf(sky, 0.0f, 1.0f) * 255.0f), 0, 255);
    v.farm[2] = (uint8_t)lroundf((1.0f-surface)*255.0f);
    v.farm[3] = 0;
    return v;
}

static bool mark_hand_nodes(const QlcgChunkCaves *cc, int first_y, int ny, bool *edited) {
    bool found = false;
    for (int i = 0; i < cc->count; i++) {
        const QlcgCave *c = cc->caves + i;
        if (c->kind != CAVE_KIND_HAND_EDIT) continue;
        int ox = (int)c->hand.x + 17, oz = (int)c->hand.z + 17, oy = (int)c->hand.y - first_y;
        for (int y = 0; y < CAVE_TILE_SIDE; y++) {
            int gy = oy + y;
            if ((unsigned)gy >= (unsigned)ny) continue;
            for (int z = 0; z < CAVE_TILE_SIDE; z++) {
                int gz = oz + z;
                if ((unsigned)gz >= SN_NZ) continue;
                for (int x = 0; x < CAVE_TILE_SIDE; x++) {
                    int gx = ox + x;
                    int node = x + CAVE_TILE_SIDE * (z + CAVE_TILE_SIDE * y);
                    if ((unsigned)gx >= SN_NX || !qlcg_cave_tile_value(c->hand.cells, node)) continue;
                    if (!found) {
                        memset(edited, 0, (size_t)ny * SN_NZ * SN_NX * sizeof(*edited));
                        found = true;
                    }
                    edited[(gy * SN_NZ + gz) * SN_NX + gx] = true;
                }
            }
        }
    }
    return found;
}

/* 手挖节点两侧按真实空腔边界求交。 */
static float hand_edge(const RegionData *reg, float x, float y, float z, int u, int v, bool air) {
    float a = 0.0f, b = 1.0f;
    for (int i = 0; i < 6; i++) {
        float t = .5f * (a + b);
        float px = x + qlcg_lerpf((float)(u & 1), (float)(v & 1), t);
        float py = y + qlcg_lerpf((float)((u >> 1) & 1), (float)((v >> 1) & 1), t);
        float pz = z + qlcg_lerpf((float)((u >> 2) & 1), (float)((v >> 2) & 1), t);
        bool open = sample_air_local(reg, px, py, pz, qlcg_region_height_at(reg, px, pz)) > 0.0f;
        if (open == air) a = t;
        else b = t;
    }
    return .5f * (a + b);
}

static bool build_cave_band(TerrainCaveMesh *mesh, const RegionData *reg, const MacroWorld *w,
                            const TerrainVert *surface_tv, double ox, double oz,
                            int first_y, int end_y) {
    const QlcgChunkCaves *cc = reg->caves;
    float y0 = (float)(first_y - 1);
    int ny = end_y - first_y + 2;
    bool edited[(SN_BAND_HEIGHT + 2) * SN_NZ * SN_NX];
    bool hand = mark_hand_nodes(cc, first_y - 1, ny, edited);
    bool rim[SN_NCZ][SN_NCX] = {false};
    if (cc->has_cutout) {
        for (int z=0; z<CHUNK_CELLS; z++) for (int x=0; x<CHUNK_CELLS; x++) {
            if (!cc->portal_cutout[z*CHUNK_CELLS+x]) continue;
            /* 补齐被切三角形及其一圈邻格 */
            for (int iz=2*z; iz<=2*z+3; iz++)
                for (int ix=2*x; ix<=2*x+3; ix++) rim[iz][ix]=true;
        }
    }
    bool col_active[SN_NX * SN_NZ] = {false};
    for (int gz = 0; gz < SN_NZ; gz++) {
        float lz = -17.0f + (float)gz;
        for (int gx = 0; gx < SN_NX; gx++) {
            float lx = -17.0f + (float)gx;
            for (int i = 0; i < cc->count; i++) {
                const QlcgCave *cv = &cc->caves[i];
                if (cv->max_y + 4 < first_y || cv->min_y - 2 > end_y) continue;
                if (lx >= cv->min_x - 2.5f && lx <= cv->max_x + 2.5f &&
                    lz >= cv->min_z - 2.5f && lz <= cv->max_z + 2.5f) {
                    col_active[gz * SN_NX + gx] = true;
                    break;
                }
            }
        }
    }

    size_t grid_n = (size_t)SN_NX * SN_NZ * (size_t)ny;
    size_t cell_n = (size_t)SN_NCX * SN_NCZ * (size_t)(ny - 1);
    float *grid_air = malloc(grid_n * sizeof(float));
    float *grid_cav = malloc(grid_n * sizeof(float));
    int *cell_vert = malloc(cell_n * sizeof(int));
    if (!grid_air || !grid_cav || !cell_vert) {
        free(grid_air);
        free(grid_cav);
        free(cell_vert);
        return false;
    }

    for (int gz = 0; gz < SN_NZ; gz++) {
        float lz = -17.0f + (float)gz;
        for (int gx = 0; gx < SN_NX; gx++) {
            if (!col_active[gz * SN_NX + gx]) continue;
            float lx = -17.0f + (float)gx;
            float h = qlcg_region_height_at(reg, lx, lz);
            for (int iy = 0; iy < ny; iy++) {
                float y = y0 + (float)iy;
                size_t idx = ((size_t)iy * SN_NZ + (size_t)gz) * SN_NX + (size_t)gx;
                float cav = qlcg_cave_cavity_at(reg, lx, y, lz, NULL);
                grid_cav[idx] = cav;
                grid_air[idx] = isfinite(h) ? fmaxf(y - h, cav) : cav;
            }
        }
    }

    bool complete = false;
    int vcap = 256;
    int vcount = 0;
    TerrainVert *verts = malloc((size_t)vcap * sizeof(TerrainVert));
    if (!verts) {
        free(grid_air);
        free(grid_cav);
        free(cell_vert);
        return false;
    }

    static const int EDGES[12][2] = {
        {0,1},{2,3},{4,5},{6,7},
        {0,2},{1,3},{4,6},{5,7},
        {0,4},{1,5},{2,6},{3,7}
    };
    memset(cell_vert, -1, cell_n * sizeof(int));

    /* 第一遍：体元中心求双顶点 */
    for (int cy = 0; cy < ny - 1; cy++) {
        for (int cz = 0; cz < SN_NCZ; cz++) {
            for (int cx = 0; cx < SN_NCX; cx++) {
                if (!col_active[cz * SN_NX + cx] || !col_active[cz * SN_NX + cx + 1] ||
                    !col_active[(cz + 1) * SN_NX + cx] || !col_active[(cz + 1) * SN_NX + cx + 1])
                    continue;
                float ca[8], ccav[8], max_cav = -100.0f;
                int mask = 0, hand_mask = 0;
                for (int k = 0; k < 8; k++) {
                    int gx = cx + (k & 1), gy = cy + ((k >> 1) & 1), gz = cz + ((k >> 2) & 1);
                    size_t gi = ((size_t)gy * SN_NZ + (size_t)gz) * SN_NX + (size_t)gx;
                    ca[k] = grid_air[gi];
                    ccav[k] = grid_cav[gi];
                    if (ccav[k] > max_cav) max_cav = ccav[k];
                    if (ca[k] > 0.0f) mask |= (1 << k);
                    if (hand && edited[gi]) hand_mask |= (1 << k);
                }
                if (mask == 0 || mask == 255 || (max_cav < -0.75f && !rim[cz][cx])) continue;

                float px = 0.0f, py = 0.0f, pz = 0.0f;
                int hits = 0;
                for (int e = 0; e < 12; e++) {
                    int u = EDGES[e][0], v = EDGES[e][1];
                    if (((mask >> u) & 1) == ((mask >> v) & 1)) continue;
                    float t = (hand_mask & ((1 << u) | (1 << v))) ?
                        hand_edge(reg, -17.0f + cx, y0 + cy, -17.0f + cz, u, v, ca[u] > 0.0f) :
                        ca[u] / (ca[u] - ca[v]);
                    px += qlcg_lerpf((float)(u & 1), (float)(v & 1), t);
                    py += qlcg_lerpf((float)((u >> 1) & 1), (float)((v >> 1) & 1), t);
                    pz += qlcg_lerpf((float)((u >> 2) & 1), (float)((v >> 2) & 1), t);
                    hits++;
                }
                if (!hits) continue;
                float inv = 1.0f / (float)hits;
                float lx = -17.0f + (float)cx + px * inv;
                float vy = y0 + ((float)cy + py * inv);
                float lz = -17.0f + (float)cz + pz * inv;
                if (vcount >= vcap) {
                    int next_cap = vcap * 2;
                    TerrainVert *nv = realloc(verts, (size_t)next_cap * sizeof(TerrainVert));
                    if (!nv) goto cleanup;
                    verts = nv;
                    vcap = next_cap;
                }
                size_t ci = ((size_t)cy * SN_NCZ + (size_t)cz) * SN_NCX + (size_t)cx;
                cell_vert[ci] = vcount;
                verts[vcount++] = make_cave_vertex(reg, w, surface_tv, lx, vy, lz, ox, oz);
            }
        }
    }

    /* 第二遍：按区块半开所有权连片 */
    for (int gy = 1; gy < ny - 1; gy++) {
        for (int gz = 1; gz <= 32; gz++) {
            for (int gx = 1; gx <= 32; gx++) {
                if (!col_active[gz * SN_NX + gx]) continue;
                size_t i0 = ((size_t)gy * SN_NZ + (size_t)gz) * SN_NX + (size_t)gx;
                bool s0 = grid_air[i0] > 0.0f;

                if (gx < 33 && col_active[gz * SN_NX + gx + 1]) {
                    bool s1 = grid_air[i0 + 1] > 0.0f;
                    if (s0 != s1) {
                        int c0 = cell_vert[((size_t)(gy - 1) * SN_NCZ + (size_t)(gz - 1)) * SN_NCX + (size_t)gx];
                        int c1 = cell_vert[((size_t)gy * SN_NCZ + (size_t)(gz - 1)) * SN_NCX + (size_t)gx];
                        int c2 = cell_vert[((size_t)gy * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)gx];
                        int c3 = cell_vert[((size_t)(gy - 1) * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)gx];
                        if (c0 >= 0 && c1 >= 0 && c2 >= 0 && c3 >= 0 &&
                            !emit_quad(mesh, verts[c0], verts[c1], verts[c2], verts[c3])) goto cleanup;
                    }
                }
                if (gz < 33 && col_active[(gz + 1) * SN_NX + gx]) {
                    bool s1 = grid_air[i0 + SN_NX] > 0.0f;
                    if (s0 != s1) {
                        int c0 = cell_vert[((size_t)(gy - 1) * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)(gx - 1)];
                        int c1 = cell_vert[((size_t)(gy - 1) * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)gx];
                        int c2 = cell_vert[((size_t)gy * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)gx];
                        int c3 = cell_vert[((size_t)gy * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)(gx - 1)];
                        if (c0 >= 0 && c1 >= 0 && c2 >= 0 && c3 >= 0 &&
                            !emit_quad(mesh, verts[c0], verts[c1], verts[c2], verts[c3])) goto cleanup;
                    }
                }
            }
        }
    }
    for (int gy = 1; gy < ny - 1; gy++) {
        for (int gz = 1; gz <= 32; gz++) {
            for (int gx = 1; gx <= 32; gx++) {
                if (!col_active[gz * SN_NX + gx]) continue;
                size_t i0 = ((size_t)gy * SN_NZ + (size_t)gz) * SN_NX + (size_t)gx;
                size_t i1 = ((size_t)(gy + 1) * SN_NZ + (size_t)gz) * SN_NX + (size_t)gx;
                if ((grid_air[i0] > 0.0f) != (grid_air[i1] > 0.0f)) {
                    int c0 = cell_vert[((size_t)gy * SN_NCZ + (size_t)(gz - 1)) * SN_NCX + (size_t)(gx - 1)];
                    int c1 = cell_vert[((size_t)gy * SN_NCZ + (size_t)(gz - 1)) * SN_NCX + (size_t)gx];
                    int c2 = cell_vert[((size_t)gy * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)gx];
                    int c3 = cell_vert[((size_t)gy * SN_NCZ + (size_t)gz) * SN_NCX + (size_t)(gx - 1)];
                    if (c0 >= 0 && c1 >= 0 && c2 >= 0 && c3 >= 0 &&
                        !emit_quad(mesh, verts[c0], verts[c1], verts[c2], verts[c3])) goto cleanup;
                }
            }
        }
    }

    complete = true;
cleanup:
    free(verts);
    free(grid_air);
    free(grid_cav);
    free(cell_vert);
    return complete;
}

bool qlcg_terrain_caves_step(TerrainCaveMesh *mesh,uint32_t *cutout_indices,int *cutout_count,bool *has_cutout,
                            const RegionData *reg,const MacroWorld *w,const TerrainVert *surface_tv,double ox,double oz) {
    const QlcgChunkCaves *cc = reg ? reg->caves : NULL;
    if (!mesh->in_progress) {
        mesh->count=0; *cutout_count=0; *has_cutout=false;
        if (!cc || !cc->count) return true;
        mesh->next_y=(int)floorf(cc->min_y)-2;
        mesh->in_progress=true;
    }
    int y=mesh->next_y;
    int end = (int)ceilf(cc->max_y) + 4;
    while (y < end) {
        int active_end = y, next = end;
        for (int i=0;i<cc->count;i++) {
            int low = (int)floorf(cc->caves[i].min_y) - 2;
            int high = (int)ceilf(cc->caves[i].max_y) + 4;
            if (low <= y && high > active_end) active_end = high;
            if (low > y && low < next) next = low;
        }
        if (active_end == y) {
            y = next;
            continue;
        }
        if (active_end > y + SN_BAND_HEIGHT) active_end = y + SN_BAND_HEIGHT;
        if (!build_cave_band(mesh,reg,w,surface_tv,ox,oz,y,active_end)) {
            mesh->count = 0;
            mesh->in_progress=false;
            return true;
        }
        mesh->next_y=active_end;
        if (active_end<end) return false;
        break;
    }
    build_cutout_ebo(cutout_indices,cutout_count,has_cutout,cc);
    mesh->in_progress=false;
    return true;
}

void qlcg_terrain_caves_build(TerrainCaveMesh *mesh,uint32_t *indices,int *count,bool *cut,
                             const RegionData *reg,const MacroWorld *w,const TerrainVert *tv,double ox,double oz) {
    if (mesh) while (!qlcg_terrain_caves_step(mesh,indices,count,cut,reg,w,tv,ox,oz)) {}
}
