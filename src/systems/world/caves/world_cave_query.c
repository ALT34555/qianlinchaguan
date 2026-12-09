#include "world_caves_internal.h"
#include "systems/world/surface/surface_stream.h"
#include "core/math_util.h"
#include <math.h>

float qlcg_cave_air_at(const RegionData *reg, float lx, float y, float lz) {
    float h = qlcg_region_height_at(reg, lx, lz);
    if (!isfinite(h)) return NAN;
    float cx, cz;
    const RegionData *chunk = qlcg_region_chunk_at(reg, lx, lz, &cx, &cz);
    if (!chunk || !chunk->caves) return y - h;
    float cav = qlcg_cave_cavity_at(chunk, cx, y, cz, NULL);
    return fmaxf(y - h, cav);
}

bool qlcg_cave_environment(const RegionData *reg, float lx, float y, float lz, float *sky) {
    if (sky) *sky = 1.0f;
    float h = qlcg_region_height_at(reg,lx,lz);
    if (!isfinite(h) || y >= h - 0.15f) return false;
    float cx, cz;
    const RegionData *chunk = qlcg_region_chunk_at(reg,lx,lz,&cx,&cz);
    if (!chunk || !chunk->caves) return false;
    float cav = qlcg_cave_cavity_at(chunk,cx,y,cz,sky);
    if (sky && cav <= -1.0f) *sky = 1.0f;
    return cav > -0.25f;
}

float qlcg_cave_sky_vis(const RegionData *reg, float lx, float y, float lz) {
    float sky;
    qlcg_cave_environment(reg,lx,y,lz,&sky);
    return sky;
}

bool qlcg_cave_is_inside(const RegionData *reg, float lx, float y, float lz) {
    return qlcg_cave_environment(reg,lx,y,lz,NULL);
}

bool qlcg_cave_portal_overlap(const RegionData *reg, float lx, float lz, float pad) {
    if (!reg || !reg->caves) return false;
    for (int i = 0; i < reg->caves->count; i++) {
        const QlcgCave *cv = &reg->caves->caves[i];
        for (int p = 0; p < cv->portal_count; p++) {
            float r = cv->portal_r[p] + pad;
            float dx = lx - cv->portal_x[p], dz = lz - cv->portal_z[p];
            if (dx * dx + dz * dz <= r * r) return true;
        }
    }
    return false;
}

static float bisect_cavity_y(const RegionData *chunk, float cx, float cz, float inside, float outside) {
    /* 固定高度网格，避免脚位改变采样相位。 */
    enum { SAMPLES_PER_METRE=256 };
    bool floor = inside > outside;
    int low = (int)floorf(fminf(inside, outside) * SAMPLES_PER_METRE);
    int high = (int)ceilf(fmaxf(inside, outside) * SAMPLES_PER_METRE);
    while (high - low > 1) {
        int mid = low + (high - low) / 2;
        float y = mid / (float)SAMPLES_PER_METRE;
        bool air = qlcg_cave_cavity_at(chunk, cx, y, cz, NULL) > 0.0f;
        if (air == floor) high = mid;
        else low = mid;
    }
    float boundary = (floor ? high : low) / (float)SAMPLES_PER_METRE;
    if ((floor ? boundary > inside : boundary < inside) &&
        qlcg_cave_cavity_at(chunk, cx, boundary, cz, NULL) <= 0.0f) return inside;
    return boundary;
}

static bool column_at(const RegionData *chunk,float cx,float cz,float h,float ref_feet,
                      float body_h,float *out_floor,float *out_ceil) {
    const QlcgChunkCaves *cc = chunk->caves;
    float mid = ref_feet + 0.5f * body_h;
    if (ref_feet > h + 0.6f && mid > cc->max_y + 1.0f) return false;
    /* 身体跨过地表时从实际洞口向下取柱 */
    float start = fminf(mid,h);
    if (!(qlcg_cave_cavity_at(chunk,cx,start,cz,NULL) > 0.0f)) return false;
    if (out_floor) {
        float inside = start, bottom = cc->min_y - 3.0f;
        while (inside > bottom) {
            float y = fmaxf(bottom,inside-0.35f);
            if (qlcg_cave_cavity_at(chunk,cx,y,cz,NULL) <= 0.0f) {
                *out_floor = bisect_cavity_y(chunk,cx,cz,inside,y);
                break;
            }
            inside = y;
        }
        if (inside <= bottom) return false;
    }
    if (out_ceil) {
        float inside = start, top = fminf(h,cc->max_y+3.0f);
        *out_ceil = INFINITY;
        while (inside < top) {
            float y = fminf(top,inside+0.35f);
            if (qlcg_cave_cavity_at(chunk,cx,y,cz,NULL) <= 0.0f) {
                *out_ceil = bisect_cavity_y(chunk,cx,cz,inside,y);
                break;
            }
            inside = y;
        }
    }
    return true;
}

bool qlcg_cave_column_at_ground(const RegionData *chunk,float x,float z,float ground,
                               float feet,float body_h,float *floor,float *ceiling) {
    return chunk && chunk->caves && isfinite(ground) &&
        column_at(chunk,x,z,ground,feet,body_h,floor,ceiling);
}

bool qlcg_cave_column(const RegionData *reg, float lx, float lz,
                      float ref_feet, float body_h, float *out_floor, float *out_ceil) {
    float cx, cz;
    const RegionData *chunk = qlcg_region_chunk_at(reg, lx, lz, &cx, &cz);
    if (!chunk || !chunk->caves) return false;
    float h = qlcg_region_height_at(reg, lx, lz);
    return qlcg_cave_column_at_ground(chunk,cx,cz,h,ref_feet,body_h,out_floor,out_ceil);
}

float qlcg_cave_rain_surface(const RegionData *reg,float x,float z) {
    float cx,cz;
    const RegionData *chunk=qlcg_region_chunk_at(reg,x,z,&cx,&cz);
    if (!chunk) return NAN;
    float h=qlcg_region_height_at(chunk,cx,cz);
    if (chunk->caves && chunk->caves->has_cutout) return qlcg_cave_open_floor(chunk,cx,cz,h);
    return h;
}

float qlcg_cave_open_floor(const RegionData *chunk,float lx,float lz,float ground) {
    float floor;
    return chunk && chunk->caves && column_at(chunk,lx,lz,ground,ground,0,&floor,NULL)?floor:ground;
}

float qlcg_cave_floor_below(const RegionData *reg,float x,float z,float ground,float feet,float height) {
    float mid = feet + height * .5f;
    if (!isfinite(ground) || !isfinite(mid) || feet > ground + .15f) return ground;
    float cx, cz, floor;
    const RegionData *chunk = qlcg_region_chunk_at(reg,x,z,&cx,&cz);
    if (!chunk || !chunk->caves) return ground;
    if (mid >= ground-.15f && (!chunk->caves->has_cutout ||
        qlcg_cave_cavity_at(chunk,cx,ground,cz,NULL) <= 0.0f)) return ground;
    return qlcg_cave_cavity_at(chunk,cx,mid,cz,NULL) > -.25f &&
        column_at(chunk,cx,cz,ground,feet,height,&floor,NULL) ? floor : ground;
}

float qlcg_cave_support_at(const RegionData *reg,float x,float z,float feet,float height) {
    return qlcg_cave_floor_below(reg,x,z,qlcg_region_height_at(reg,x,z),feet,height);
}

typedef struct {
    const RegionData *chunk;
    float x, z, ground;
} CaveBodyColumn;

static CaveBodyColumn body_column(const RegionData *reg, float x, float z, bool cave_only) {
    CaveBodyColumn col={0};
    col.chunk = qlcg_region_chunk_at(reg,x,z,&col.x,&col.z);
    if (col.chunk && (!cave_only || col.chunk->caves))
        col.ground=qlcg_region_height_at(col.chunk,col.x,col.z);
    return col;
}

static float body_air(const CaveBodyColumn *col, float y, float radius) {
    float air = y - col->ground;
    if (air >= radius || !col->chunk || !col->chunk->caves) return air;
    return fmaxf(air,qlcg_cave_cavity_at(col->chunk,col->x,y,col->z,NULL));
}

static bool body_obstructed(const RegionData *reg, float x, float feet, float z,
                            float body_h, float half, const float *from) {
    CaveBodyColumn next = body_column(reg,x,z,true), old = {0};
    if (!next.chunk || !next.chunk->caves || feet >= next.ground) return false;
    float r = fminf(half,body_h*0.25f);
    float offsets[] = {1.5f*r, body_h*.5f, body_h*.94f, body_h};
    float radii[] = {r*.75f, r, r, r*.3f};
    for (int i=0; i<4; i++) {
        float air = body_air(&next,feet+offsets[i],radii[i]);
        if (air >= radii[i]) continue;
        if (!from) return true;
        if (!old.chunk) old = body_column(reg,from[0],from[2],false);
        /* 已贴岩的部位只准沿壁或远离 */
        if (!old.chunk || air < body_air(&old,from[1]+offsets[i],radii[i])) return true;
    }
    return false;
}

bool qlcg_cave_blocked(const RegionData *reg, float x, float feet, float z,
                       float body_h, float half) {
    return body_obstructed(reg,x,feet,z,body_h,half,NULL);
}

bool qlcg_cave_motion_blocked(const RegionData *reg, float x, float feet, float z,
                              float nx, float ny, float nz, float body_h, float half) {
    const float from[] = {x,feet,z};
    return body_obstructed(reg,nx,ny,nz,body_h,half,from);
}

bool qlcg_cave_raycast(const RegionData *reg,
                       float ox, float oy, float oz,
                       float dx, float dy, float dz, float max_dist,
                       float *out_t, float *out_x, float *out_y, float *out_z) {
    if (!reg) return false;
    float t = 0.2f, prev_t = 0.0f;
    while (t <= max_dist) {
        float px = ox + dx * t, py = oy + dy * t, pz = oz + dz * t;
        const RegionData *chunk = qlcg_region_chunk_at(reg, px, pz, NULL, NULL);
        if (!chunk) return false;
        float air = qlcg_cave_air_at(reg, px, py, pz);
        if (!isfinite(air)) return false;
        if (air <= 0.0f) {
            float lo = prev_t, hi = t;
            for (int k = 0; k < 5; k++) {
                float mid = 0.5f * (lo + hi);
                float ma = qlcg_cave_air_at(reg, ox + dx * mid, oy + dy * mid, oz + dz * mid);
                if (ma <= 0.0f) hi = mid; else lo = mid;
            }
            float hit_t = 0.5f * (lo + hi);
            if (out_t) *out_t = hit_t;
            if (out_x) *out_x = ox + dx * hit_t;
            if (out_y) *out_y = oy + dy * hit_t;
            if (out_z) *out_z = oz + dz * hit_t;
            return true;
        }
        prev_t = t;
        t += qlcg_clampf(air * 0.5f, 0.18f, 2.0f);
    }
    return false;
}
