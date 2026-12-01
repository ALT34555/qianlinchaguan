#include "surface_worker.h"
#include "world_caves_internal.h"
#include "cave_ore.h"
#include "cave_sites_internal.h"
#include "cave_works.h"
#include "planet_macro.h"
#include "surface_stream.h"
#include "surface_internal.h"
#include "world_infinite.h"
#include "surface_detail.h"
#include "surface_islands.h"
#include "hydrology/hydrology_lakes.h"
#include "hydrology/hydrology_river.h"
#include "hydrology/hydrology_sources.h"
#include "hydrology/hydrology_oxbow.h"
#include "hydrology/hydrology_archive.h"
#include "../../core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CAVE_CACHE_SLOTS = 512, CAVE_NEIGHBOR_SLOTS = 64 };

typedef struct {
    uint32_t seed;
    int ix, iz;
    bool valid, has_cave;
    QlcgCave cave;
} CaveLatticeSlot;

enum {
    BED_HEIGHT, BED_SPILL, BED_LEVEL, BED_RIVER_WIDTH, BED_TEMPERATURE,
    BED_MOISTURE, BED_DESERT, BED_FOREST, BED_UPLIFT, BED_FIELD_COUNT
};

/* 创世地形基线只驻内存 */
typedef struct CaveGeology {
    int reserved_count, river_count;
    uint32_t terrain_version;
    struct { int x, z; } reserved[MAX_FACTIONS];
    double *flow;
    float *field[BED_FIELD_COUNT];
    uint8_t *water;
} CaveGeology;

bool qlcg_cave_is_geology_survey(const MacroWorld *w) {
    return w && w->cave_geology && w->flow==w->cave_geology->flow;
}

bool qlcg_caves_capture_geology(MacroWorld *w) {
    if (w->opt.cave_generation==QLCG_CAVES_NONE) return true;
    const float *source[BED_FIELD_COUNT] = {
        [BED_HEIGHT]=w->height, [BED_SPILL]=w->spill, [BED_LEVEL]=w->level,
        [BED_RIVER_WIDTH]=w->river_width, [BED_TEMPERATURE]=w->temperature,
        [BED_MOISTURE]=w->moisture, [BED_DESERT]=w->desert_factor, [BED_FOREST]=w->forest_bonus,
        [BED_UPLIFT]=w->uplift
    };
    size_t n = (size_t)w->cell_count;
    size_t stride = sizeof(double) + BED_FIELD_COUNT * sizeof(float) + sizeof(uint8_t);
    CaveGeology *g = calloc(1, sizeof(*g) + n * stride);
    if (!g) return false;
    g->flow = (double *)(g+1);
    memcpy(g->flow,w->flow,n*sizeof(*g->flow));
    float *field = (float *)(g->flow+n);
    for (int i=0;i<BED_FIELD_COUNT;i++) {
        g->field[i]=field;
        if (source[i]) memcpy(field,source[i],n*sizeof(*field));
        field+=n;
    }
    g->water=(uint8_t *)field;
    memcpy(g->water,w->water,n);
    g->terrain_version=qlcg_river_archive_terrain(w);
    g->river_count = w->river_count;
    w->cave_geology=g;
    qlcg_caves_refresh_reservations(w);
    qlcg_source_rivers_free(w);
    return true;
}

void qlcg_caves_refresh_reservations(MacroWorld *w) {
    CaveGeology *g=w->cave_geology;
    if (!g) return;
    qlcg_caves_world_free(w);
    g->reserved_count=0;
    for (int i = 0; i < w->faction_count; ++i) {
        if (!w->factions[i].active) continue;
        int slot = g->reserved_count++;
        g->reserved[slot].x = w->factions[i].cx;
        g->reserved[slot].z = w->factions[i].cz;
    }
}

bool qlcg_cave_ore_geology(const MacroWorld *w, float x, float z,
                          float *ground, float *wetness, float *uplift) {
    const CaveGeology *g = w->cave_geology;
    if (!g) return false;
    int cell = qlcg_world_cell_at_wxz(w, x, z);
    *ground = g->field[BED_HEIGHT][cell];
    *wetness = qlcg_clampf(g->field[BED_MOISTURE][cell] + g->field[BED_FOREST][cell], 0, 1);
    *uplift = g->field[BED_UPLIFT][cell];
    return true;
}

typedef struct { int ix,iz; uint16_t candidates; bool valid; } CaveNeighborhood;
typedef struct CaveLatticeCache {
    MacroWorld survey;
    uint32_t seed;
    QlcgCaveConfig cfg;
    CaveLatticeSlot slots[CAVE_CACHE_SLOTS];
    struct { int ix,iz; bool valid; } river_miss[CAVE_NEIGHBOR_SLOTS];
    CaveNeighborhood neighborhoods[CAVE_NEIGHBOR_SLOTS];
} CaveLatticeCache;

QlcgCaveConfig qlcg_cave_default_config(void) {
    return (QlcgCaveConfig){
        .cliff_cave_chance = 0.55f,
        .tunnel_chance = 0.35f,
        .civ_tunnel_density = 0.0f,
        .min_slope_cave = 0.38f,
        .min_slope_tunnel = 0.28f,
        .min_cover_m = 4.5f,
        .underground_chance = 0.16f,
        .underground_entrance_chance = 0.42f
    };
}

void qlcg_caves_world_free(MacroWorld *w) {
    if (!w) return;
    if (w->cave_cache) {
        qlcg_terrain_detail_free(&w->cave_cache->survey);
        qlcg_islands_free(&w->cave_cache->survey);
        qlcg_source_rivers_free(&w->cave_cache->survey);
        qlcg_oxbow_free(&w->cave_cache->survey);
        qlcg_river_surface_free(&w->cave_cache->survey);
        qlcg_river_archive_free(&w->cave_cache->survey);
    }
    free(w->cave_cache);
    w->cave_cache = NULL;
}

void qlcg_chunk_caves_free(QlcgChunkCaves *caves) {
    free(caves);
}

static float sminf(float a, float b, float k) {
    float h = qlcg_clampf(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
    return qlcg_lerpf(b, a, h) - k * h * (1.0f - h);
}

static float smaxf(float a, float b, float k) {
    float h = qlcg_clampf(0.5f + 0.5f * (a - b) / k, 0.0f, 1.0f);
    return qlcg_lerpf(b, a, h) + k * h * (1.0f - h);
}

float qlcg_cave_portal_light(float dist) {
    float d = fmaxf(0.0f, dist) / 7.5f;
    return 1.0f / (1.0f + d * d);
}

static float fissure_cavity(const QlcgCaveSegment *s, float x, float y, float z,
                            float wx, float wz, uint32_t seed, float *out_sky) {
    static const float axis[8][2] = {
        {1,0}, {.92388f,.38268f}, {.707107f,.707107f}, {.38268f,.92388f},
        {0,1}, {-.38268f,.92388f}, {-.707107f,.707107f}, {-.92388f,.38268f}
    };
    const float *u = axis[s->fissure_axis-1];
    float stretch = s->ry / s->rx;
    float x0 = x - s->ax, y0 = y - s->ay, z0 = z - s->az;
    float dx = s->bx - s->ax, dy = s->by - s->ay, dz = s->bz - s->az;
    float a = (x0*u[0] + z0*u[1]) * stretch, b = z0*u[0] - x0*u[1];
    float da = (dx*u[0] + dz*u[1]) * stretch, db = dz*u[0] - dx*u[1];
    float t = qlcg_clampf((a*da + y0*dy + b*db) / (da*da + dy*dy + db*db), 0.0f, 1.0f);
    a -= t*da; b -= t*db; y0 -= t*dy;
    float d = s->ry - sqrtf(a*a + y0*y0 + b*b);
    if (d > -2.5f && d < 3.5f)
        d += s->noise_amp * qlcg_noise3(wx*0.18f, y*0.22f, wz*0.18f, seed);
    if (out_sky && s->feature && !s->portal_mask) {
        *out_sky=qlcg_lerpf(s->sky_a,s->sky_b,t);
    } else if (out_sky) {
        float distance = (1.0f-t) * sqrtf(dx*dx + dy*dy + dz*dz);
        *out_sky = qlcg_cave_portal_light(fmaxf(0.0f, distance - 3.0f));
    }
    return d;
}

static float segment_cavity(const QlcgCaveSegment *s, float x, float y, float z,
                            float wx, float wz, uint32_t seed, bool engineered, float *out_sky) {
    if (s->fissure_axis) return fissure_cavity(s, x, y, z, wx, wz, seed, out_sky);
    float dx = s->bx - s->ax, dy = s->by - s->ay, dz = s->bz - s->az;
    float l2 = dx * dx + dy * dy + dz * dz;
    float t = l2 > 1e-6f ? qlcg_clampf(((x - s->ax) * dx + (y - s->ay) * dy + (z - s->az) * dz) / l2, 0.0f, 1.0f) : 0.0f;
    float cx = s->ax + dx * t;
    float cy = s->ay + dy * t;
    float cz = s->az + dz * t;
    float off_x = x - cx, off_z = z - cz;
    if (s->cap_rx > 0) {
        float length = hypotf(dx, dz);
        float along = (off_x * dx + off_z * dz) / length;
        float scale = along * (s->rx / s->cap_rx - 1) / length;
        off_x += dx * scale;
        off_z += dz * scale;
    }
    float d_xz = hypotf(off_x, off_z);
    float H = 2.0f * s->ry;
    float yc = cy + 0.42f * H;
    float vy = y >= yc ? (y - yc) / fmaxf(0.1f, 0.58f * H) : (yc - y) / fmaxf(0.1f, 0.42f * H);
    float q = hypotf(d_xz / fmaxf(0.5f, s->rx), vy);
    float d_arch = (1.0f - q) * fminf(s->rx, s->ry);
    float d_floor = y - cy;
    float d = sminf(d_arch, d_floor, fmaxf(0.2f, 0.55f * s->floor_flat));
    /* 洞底保持平缓便于通行 */
    if (s->noise_amp > 0.001f && d > -2.5f && d < 3.5f) {
        float floor_mask = qlcg_smoothf(0.15f, 1.35f, y - cy);
        float n = qlcg_noise3(wx * 0.18f, y * 0.22f, wz * 0.18f, seed);
        d += n * s->noise_amp * floor_mask;
    }
    if (out_sky) {
        float length=engineered?hypotf(dx,dz):0;
        *out_sky=engineered?qlcg_cave_portal_light(fminf(s->sky_a+t*length,s->sky_b+(1-t)*length))
                           :qlcg_lerpf(s->sky_a,s->sky_b,t);
    }
    return d;
}

float qlcg_cave_shape_at(const QlcgCave *c,float x,float y,float z) {
    if(!c->seg_count || x<c->min_x || x>c->max_x || z<c->min_z || z>c->max_z || y<c->min_y || y>c->max_y)return -100;
    float best=-100,wx=x-c->segs[0].ax,wz=z-c->segs[0].az;
    for(int i=0;i<c->seg_count;i++){
        float v=segment_cavity(c->segs+i,x,y,z,wx,wz,c->id^0x524f434bu,false,NULL);
        best=smaxf(best,v,.85f);
    }
    return best;
}

static float cave_field(const RegionData *chunk,float lx,float y,float lz,float *out_sky,bool edits) {
    if (!chunk || !chunk->caves || chunk->caves->count == 0) {
        if (out_sky) *out_sky = 1.0f;
        return -100.0f;
    }
    const QlcgChunkCaves *cc = chunk->caves;
    if (y < cc->min_y - 3.0f || y > cc->max_y + 3.0f) {
        if (out_sky) *out_sky = 1.0f;
        return -100.0f;
    }
    float best = -100.0f, air_weight=0, rock_weight=0;
    float sky_num = 0.0f, sky_den = 0.0f, sky_peak = -INFINITY;
    for (int i = 0; i < cc->count; i++) {
        const QlcgCave *cv = &cc->caves[i];
        if (lx < cv->min_x - 3.0f || lx > cv->max_x + 3.0f ||
            lz < cv->min_z - 3.0f || lz > cv->max_z + 3.0f ||
            y < cv->min_y - 3.0f || y > cv->max_y + 3.0f)
            continue;
        if (cv->kind==CAVE_KIND_HAND_EDIT) {
            if (edits) qlcg_cave_hand_weights(cv,lx,y,lz,&air_weight,&rock_weight);
            continue;
        }
        float wx = lx - cv->segs[0].ax, wz = lz - cv->segs[0].az;
        for (int s = 0; s < cv->seg_count; s++) {
            float seg_sky = 1.0f;
            float d = segment_cavity(&cv->segs[s], lx, y, lz, wx, wz, cv->id ^ 0x524f434bu, cv->kind==CAVE_KIND_CIV_TUNNEL, out_sky ? &seg_sky : NULL);
            best = (best <= -99.0f) ? d : smaxf(best, d, 0.85f);
            if (out_sky) {
                if (d > sky_peak) {
                    float scale = expf((sky_peak - d) * 1.8f);
                    sky_num *= scale;
                    sky_den *= scale;
                    sky_peak = d;
                }
                float w = expf((d - sky_peak) * 1.8f);
                sky_num += w * seg_sky;
                sky_den += w;
            }
        }
    }
    if (out_sky) *out_sky = sky_den > 1e-6f ? qlcg_clampf(sky_num / sky_den, 0.0f, 1.0f) : 1.0f;
    float weight=air_weight+rock_weight;
    if (weight>0) {
        if(out_sky && sky_den==0) *out_sky=chunk->caves->has_cutout?.45f:.04f;
        if(air_weight>0 && chunk->heights) {
            float h=qlcg_region_height_at(chunk,lx,lz);
            if(isfinite(h) && y>=h-1)best=fmaxf(best,fminf(0,y-h));
        }
        best=qlcg_clampf(best,-1,1)*fmaxf(0,1-weight)+air_weight-rock_weight;
    }
    return best;
}
float qlcg_cave_cavity_at(const RegionData *c,float x,float y,float z,float *sky) {
    return cave_field(c,x,y,z,sky,true);
}
float qlcg_cave_base_at(const RegionData *c,float x,float y,float z) {
    return cave_field(c,x,y,z,NULL,false);
}

void qlcg_cave_sample_ground(const MacroWorld *w, float wx, float wz, float *out_h, float *out_wl) {
    float h, wl;
    qlcg_sample_surface_point(w, wx, wz, &h, &wl, NULL, NULL, NULL, NULL, NULL, NULL);
    if (out_h) *out_h = h;
    if (out_wl) *out_wl = wl;
}

static void sample_grad(const MacroWorld *w, float wx, float wz, float eps,
                        float *out_h, float *out_wl, float *out_gx, float *out_gz) {
    float hc = 0.0f, wc = -1e9f, hx0 = 0.0f, hx1 = 0.0f, hz0 = 0.0f, hz1 = 0.0f;
    qlcg_cave_sample_ground(w, wx, wz, &hc, &wc);
    qlcg_cave_sample_ground(w, wx - eps, wz, &hx0, NULL);
    qlcg_cave_sample_ground(w, wx + eps, wz, &hx1, NULL);
    qlcg_cave_sample_ground(w, wx, wz - eps, &hz0, NULL);
    qlcg_cave_sample_ground(w, wx, wz + eps, &hz1, NULL);
    *out_h = hc;
    *out_wl = wc;
    *out_gx = (hx1 - hx0) / (2.0f * eps);
    *out_gz = (hz1 - hz0) / (2.0f * eps);
}

bool qlcg_cave_portal_reserved(const MacroWorld *w, float wx, float wz) {
    int cx = (int)floorf(wx / (float)CHUNK_SIZE);
    int cz = (int)floorf(wz / (float)CHUNK_SIZE);
    const CaveGeology *g = w->cave_geology;
    for (int i = 0; g && i < g->reserved_count; ++i) {
        int dx = cx - g->reserved[i].x;
        if (cz == g->reserved[i].z && (dx == 0 ||
            (!qlcg_world_flat(w) && dx % w->equator_chunks == 0))) return true;
    }
    return false;
}

void qlcg_cave_bounds(QlcgCave *cv) {
    cv->min_x = cv->min_y = cv->min_z = 1e9f;
    cv->max_x = cv->max_y = cv->max_z = -1e9f;
    for (int i = 0; i < cv->seg_count; i++) {
        const QlcgCaveSegment *s = &cv->segs[i];
        float pad_x = s->rx + s->noise_amp + 1.5f;
        float pad_y = (s->fissure_axis ? s->ry : 2.0f*s->ry) + s->noise_amp + 1.5f;
        float below = s->fissure_axis ? pad_y : 1.5f;
        cv->min_x = fminf(cv->min_x, fminf(s->ax, s->bx) - pad_x);
        cv->max_x = fmaxf(cv->max_x, fmaxf(s->ax, s->bx) + pad_x);
        cv->min_z = fminf(cv->min_z, fminf(s->az, s->bz) - pad_x);
        cv->max_z = fmaxf(cv->max_z, fmaxf(s->az, s->bz) + pad_x);
        cv->min_y = fminf(cv->min_y, fminf(s->ay, s->by) - below);
        cv->max_y = fmaxf(cv->max_y, fmaxf(s->ay, s->by) + pad_y);
    }
}

static bool build_through_tunnel(const MacroWorld *w, const QlcgCaveConfig *cfg,
                                 float cx, float cz, uint32_t seed, QlcgCave *out) {
    float best_h = -1e9f, peak_x = cx, peak_z = cz;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        float px = cx + (float)i * 32.0f, pz = cz + (float)j * 32.0f, h = 0.0f, wl = -1e9f;
        qlcg_cave_sample_ground(w, px, pz, &h, &wl);
        if (h > best_h) { best_h = h; peak_x = px; peak_z = pz; }
    }
    if (best_h < 10.0f) return false;

    float rx = 3.2f + ((seed >> 4) & 255u) / 255.0f * 1.4f;
    float ry = 2.5f + ((seed >> 12) & 255u) / 255.0f * 0.9f;
    float base_ang = ((seed >> 20) & 255u) / 255.0f * QLCG_PI;
    for (int d = 0; d < 4; d++) {
        float ang = base_ang + (float)d * (QLCG_PI * 0.25f);
        float dx = cosf(ang), dz = sinf(ang);
        float ax = 0, az = 0, ah = 0, bx = 0, bz = 0, bh = 0;
        bool found_a = false, found_b = false;
        for (float dist = 12.0f; dist <= 64.0f; dist += 6.0f) {
            if (!found_a) {
                float px = peak_x - dx * dist, pz = peak_z - dz * dist, h = 0, wl = -1e9f, gx = 0, gz = 0;
                sample_grad(w, px, pz, 4.0f, &h, &wl, &gx, &gz);
                float slope = hypotf(gx, gz);
                if (h > fmaxf(0.0f, wl) + 1.5f && best_h - h >= 8.0f &&
                    slope >= cfg->min_slope_tunnel && gx * dx + gz * dz > slope * 0.35f) {
                    ax = px; az = pz; ah = h; found_a = true;
                }
            }
            if (!found_b) {
                float px = peak_x + dx * dist, pz = peak_z + dz * dist, h = 0, wl = -1e9f, gx = 0, gz = 0;
                sample_grad(w, px, pz, 4.0f, &h, &wl, &gx, &gz);
                float slope = hypotf(gx, gz);
                if (h > fmaxf(0.0f, wl) + 1.5f && best_h - h >= 8.0f &&
                    slope >= cfg->min_slope_tunnel && -(gx * dx + gz * dz) > slope * 0.35f) {
                    bx = px; bz = pz; bh = h; found_b = true;
                }
            }
            if (found_a && found_b) break;
        }
        if (!found_a || !found_b) continue;
        float span = hypotf(bx - ax, bz - az);
        bool recent=w->opt.cave_generation>=QLCG_CAVES_SKYLIGHTS;
        if (span < 22.0f || span > (recent?90.0f:130.0f)) continue;
        if (fabsf(ah - bh) / span > 0.25f) continue;
        if (qlcg_cave_portal_reserved(w, ax, az) || qlcg_cave_portal_reserved(w, bx, bz)) continue;

        float sx = ax - dx * 3.0f, sz = az - dz * 3.0f;
        float ex = bx + dx * 3.0f, ez = bz + dz * 3.0f;
        float ay = ah - 0.15f, by = bh - 0.15f;
        float bend = (((seed >> 8) & 255u) / 255.0f - 0.5f) * fminf(14.0f, span * 0.16f);
        float nx = -dz, nz = dx;
        int nseg = span > 55.0f ? 5 : 4;
        float pts_x[6], pts_y[6], pts_z[6];
        for (int k = 0; k <= nseg; k++) {
            float t = (float)k / (float)nseg;
            float arch = sinf(t * QLCG_PI);
            pts_x[k] = qlcg_lerpf(sx, ex, t) + nx * bend * arch;
            pts_z[k] = qlcg_lerpf(sz, ez, t) + nz * bend * arch;
            pts_y[k] = qlcg_lerpf(ay, by, t);
            if (k > 0 && k < nseg) {
                float mh = 0.0f;
                qlcg_cave_sample_ground(w, pts_x[k], pts_z[k], &mh, NULL);
                if (mh - (pts_y[k] + 2.0f * ry) < (recent?fmaxf(6.0f,cfg->min_cover_m):cfg->min_cover_m)) {
                    nseg = 0;
                    break;
                }
            }
        }
        if (nseg == 0) continue;

        float total_len = 0.0f, acc_len[6] = {0.0f};
        for (int k = 0; k < nseg; k++) {
            total_len += hypotf(pts_x[k + 1] - pts_x[k], pts_z[k + 1] - pts_z[k]);
            acc_len[k + 1] = total_len;
        }
        memset(out, 0, sizeof(*out));
        out->id = seed;
        out->kind = CAVE_KIND_NATURAL_TUNNEL;
        out->seg_count = (uint8_t)nseg;
        out->portal_count = 2;
        out->portal_x[0] = ax; out->portal_y[0] = ay; out->portal_z[0] = az; out->portal_r[0] = rx + 2.0f;
        out->portal_x[1] = bx; out->portal_y[1] = by; out->portal_z[1] = bz; out->portal_r[1] = rx + 2.0f;
        for (int k = 0; k < nseg; k++) {
            float da = acc_len[k], db = acc_len[k + 1];
            float sa = fmaxf(qlcg_cave_portal_light(da), qlcg_cave_portal_light(total_len - da));
            float sb = fmaxf(qlcg_cave_portal_light(db), qlcg_cave_portal_light(total_len - db));
            out->segs[k] = (QlcgCaveSegment){
                .ax = pts_x[k], .ay = pts_y[k], .az = pts_z[k],
                .bx = pts_x[k + 1], .by = pts_y[k + 1], .bz = pts_z[k + 1],
                .rx = rx, .ry = ry, .floor_flat = 0.90f, .noise_amp = 0.42f,
                .sky_a = sa, .sky_b = sb,
                .portal_mask = (uint8_t)((k == 0 ? 1u : 0u) | (k == nseg - 1 ? 2u : 0u))
            };
        }
        return true;
    }
    return false;
}

static bool build_cliff_shelter(const MacroWorld *w, float x, float z, float ux, float uz,
                                uint32_t seed, QlcgCave *out) {
    const float width = 5.5f + ((seed >> 4) & 255u) / 255.0f * 4.0f;
    const float height = 3.8f + ((seed >> 12) & 255u) / 255.0f * 2.4f;
    const float depth = 6.5f + ((seed >> 20) & 255u) / 255.0f * 7.0f;
    const float offsets[] = {0, -5, 5, -9, 9};
    for (float setback = 2; setback <= 10; setback += 4) for (int i=0;i<5;i++) {
        float side_offset = offsets[i];
        float mouth_x = x - ux * setback - uz * side_offset;
        float mouth_z = z - uz * setback + ux * side_offset;
        float floor, water;
        qlcg_cave_sample_ground(w,mouth_x,mouth_z,&floor,&water);
        if (floor < fmaxf(0.0f, water) + 0.75f ||
            qlcg_cave_portal_reserved(w, mouth_x, mouth_z)) continue;
        float ax = mouth_x - ux * 2, az = mouth_z - uz * 2;
        float entry, entry_water;
        qlcg_cave_sample_ground(w, ax, az, &entry, &entry_water);
        if (fabsf(floor - entry) > 0.85f || entry < entry_water + 0.5f) continue;
        float run = depth * 0.81f;
        float bx = mouth_x + ux * run, bz = mouth_z + uz * run;
        float cover = INFINITY;
        for (int side = -1; side <= 1; side++) {
            float off = side * width * 0.55f, h;
            qlcg_cave_sample_ground(w, bx - uz * off, bz + ux * off, &h, NULL);
            cover = fminf(cover, h - floor);
        }
        if (cover < 2 * height + 1.0f) continue;
        *out = (QlcgCave){
            .id = seed, .kind = CAVE_KIND_CLIFF_CAVE, .shelter = true, .seg_count = 1,
            .portal_count = 1, .portal_x = {mouth_x}, .portal_y = {floor}, .portal_z = {mouth_z},
            .portal_r = {width + 2.2f},
            .segs = {{.ax = ax, .ay = floor + 0.03f, .az = az,
                      .bx = bx, .by = floor - 0.16f, .bz = bz,
                      .rx = width, .ry = height, .cap_rx = depth - run,
                      .floor_flat = 0.92f, .noise_amp = 0.26f,
                      .sky_a = 1.0f, .sky_b = 0.43f, .portal_mask = 1u}}
        };
        return true;
    }
    return false;
}

static bool build_cliff_cave(const MacroWorld *w, const QlcgCaveConfig *cfg,
                             float cx, float cz, uint32_t seed, QlcgCave *out) {
    float best_score = 0.0f, sx = cx, sz = cz, sh = 0.0f, sgx = 0.0f, sgz = 0.0f;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        float px = cx + (float)i * 28.0f, pz = cz + (float)j * 28.0f;
        float h = 0, wl = -1e9f, gx = 0, gz = 0;
        sample_grad(w, px, pz, 4.0f, &h, &wl, &gx, &gz);
        float slope = hypotf(gx, gz);
        if (h > fmaxf(0.0f, wl) + 1.5f && slope >= cfg->min_slope_cave && slope > best_score) {
            best_score = slope; sx = px; sz = pz; sh = h; sgx = gx; sgz = gz;
        }
    }
    if (best_score <= 0.0f || qlcg_cave_portal_reserved(w, sx, sz)) return false;

    float ux = sgx / best_score, uz = sgz / best_score;
    if (w->opt.cave_generation >= QLCG_CAVES_SHELTERS && best_score >= 0.55f &&
        qlcg_hash_u32(seed ^ 0x5348454cu) % 100u < 36u &&
        build_cliff_shelter(w, sx, sz, ux, uz, seed, out)) return true;
    float base_rx = 2.6f + ((seed >> 4) & 255u) / 255.0f * 1.4f;
    float base_ry = 2.2f + ((seed >> 12) & 255u) / 255.0f * 1.0f;
    float px = sx - ux * 3.0f, py = sh - 0.15f, pz = sz - uz * 3.0f;
    float ang = atan2f(uz, ux);

    memset(out, 0, sizeof(*out));
    out->id = seed;
    out->kind = CAVE_KIND_CLIFF_CAVE;
    out->portal_count = 1;
    out->portal_x[0] = sx; out->portal_y[0] = py; out->portal_z[0] = sz; out->portal_r[0] = base_rx + 2.0f;

    int target_segs = 4 + (int)((seed >> 20) % 4u);
    int chamber_idx = (target_segs >= 5 && ((seed >> 24) & 3u) == 0) ? target_segs - 2 : -1;
    bool current=w->opt.cave_generation>=QLCG_CAVES_SKYLIGHTS;
    bool deep=current && (seed&1u);
    float target_length=0;
    int branches=0, chambers=0;
    if (current) {
        float roll=((seed>>8)&255u)/255.0f;
        target_length=deep?46+73*roll:16+18*roll;
        target_segs=deep?5+(int)((seed>>20)%4u):3;
        chamber_idx=deep?2:-1;
    }
    float dist_acc = 0.0f;
    uint32_t rng = seed ^ 0x9e3779b9u;
    for (int k = 0; k < target_segs && out->seg_count < QLCG_CAVE_MAX_SEGS; k++) {
        float step_len = (k == 0) ? 10.0f : 8.5f + qlcg_rand01(&rng) * 5.0f;
        if (current && k>0) step_len=(target_length-10)/(target_segs-1);
        float turn = (k == 0) ? 0.0f : (qlcg_rand01(&rng) - 0.5f) * 0.72f;
        ang += turn;
        float grade = (k == 0) ? -0.02f : -0.10f + qlcg_rand01(&rng) * 0.14f;
        float nx = px + cosf(ang) * step_len;
        float nz = pz + sinf(ang) * step_len;
        float ny = py + step_len * grade;
        float seg_rx = base_rx * (0.85f + 0.30f * qlcg_rand01(&rng));
        float seg_ry = base_ry * (0.85f + 0.25f * qlcg_rand01(&rng));
        bool chamber=k==chamber_idx || (deep && target_segs>=7 && (seed&16u) && k==target_segs-2);
        if (chamber) { seg_rx *= 1.65f; seg_ry *= 1.45f; }

        float mh = 0.0f;
        qlcg_cave_sample_ground(w, nx, nz, &mh, NULL);
        float max_floor = mh - 2.0f * seg_ry - cfg->min_cover_m;
        if (k > 0 && ny > max_floor) {
            float clamped = max_floor;
            if ((py - clamped) / step_len <= 0.26f) ny = clamped;
            else break;
        }
        if (k == 0 && mh - (ny + 2.0f * seg_ry) < 2.2f) return false;

        float next_dist = dist_acc + step_len;
        out->segs[out->seg_count++] = (QlcgCaveSegment){
            .ax = px, .ay = py, .az = pz,
            .bx = nx, .by = ny, .bz = nz,
            .rx = seg_rx, .ry = seg_ry, .floor_flat = 0.85f, .noise_amp = 0.45f,
            .sky_a = qlcg_cave_portal_light(dist_acc), .sky_b = qlcg_cave_portal_light(next_dist),
            .portal_mask = (uint8_t)(k == 0 ? 1u : 0u)
        };
        if (chamber) chambers++;
        bool fork=current?(deep && (k==2 || ((seed&32u) && k==target_segs-2))):
            (k>=2 && k<=target_segs-2 && (seed&7u)==0);
        if (fork && out->seg_count + 2 <= QLCG_CAVE_MAX_SEGS) {
            float bang = ang + (k & 1 ? 0.95f : -0.95f);
            float bx = nx + cosf(bang) * 9.0f, bz = nz + sinf(bang) * 9.0f, by = ny - 0.5f;
            float bh = 0.0f;
            qlcg_cave_sample_ground(w, bx, bz, &bh, NULL);
            if (bh - (by + 2.0f * base_ry) >= cfg->min_cover_m) {
                branches++;
                out->segs[out->seg_count++] = (QlcgCaveSegment){
                    .ax = nx, .ay = ny, .az = nz, .bx = bx, .by = by, .bz = bz,
                    .rx = base_rx * 0.85f, .ry = base_ry * 0.85f,
                    .floor_flat = 0.80f, .noise_amp = 0.45f,
                    .sky_a = qlcg_cave_portal_light(next_dist),
                    .sky_b = qlcg_cave_portal_light(next_dist + 9.0f),
                    .portal_mask = 0u
                };
            }
        }
        px = nx; py = ny; pz = nz; dist_acc = next_dist;
    }
    if (out->seg_count < 2) return false;
    if (current) {
        if (deep && (dist_acc<45 || !chambers || !branches)) return false;
        if (!deep && dist_acc<15) return false;
        if (deep) qlcg_cave_add_skylight(w,out);
    }
    return true;
}

static CaveLatticeCache *ensure_cache(const MacroWorld *w, const QlcgCaveConfig *cfg) {
    MacroWorld *mw = (MacroWorld *)w;
    if (!mw->cave_cache) {
        mw->cave_cache = calloc(1, sizeof(CaveLatticeCache));
        if (!mw->cave_cache) return NULL;
        MacroWorld *s = &mw->cave_cache->survey;
        qlcg_world_copy_surface(s,w);
        s->creator_regions=NULL;s->creator_links=NULL;
        /* 地质快照只采样天然地表 */
        qlcg_creator_set_civilization(&s->opt, QLCG_CIV_NONE, 1);
        s->cave_cache = NULL;
        s->cave_water = NULL;
        s->cave_works = NULL;
        s->cave_deposits = NULL;
        s->terrain_detail = NULL;
        s->island_catalog = NULL;
        s->river_archive = NULL;
        s->river_surface = NULL;
        s->source_rivers = NULL;
        s->oxbow_catalog = NULL;
        s->event_cells = NULL;
        s->chunk_deltas = NULL;
        s->delta_count = 0;
        s->delta_index = NULL;
        s->planes = NULL;
        if (w->cave_geology) {
            const CaveGeology *g = w->cave_geology;
            s->flow=g->flow;
            s->height=g->field[BED_HEIGHT];
            s->spill=g->field[BED_SPILL];
            s->level=g->field[BED_LEVEL];
            s->river_width=g->field[BED_RIVER_WIDTH];
            s->temperature=g->field[BED_TEMPERATURE];
            s->moisture=g->field[BED_MOISTURE];
            s->desert_factor=g->field[BED_DESERT];
            s->forest_bonus=g->field[BED_FOREST];
            s->water=g->water;
            s->river_count=g->river_count;
            if (g->terrain_version != QLCG_TERRAIN_VERSION) {
                s->river_archive=qlcg_river_archive_create(g->terrain_version);
                if (!s->river_archive) {
                    free(mw->cave_cache);
                    mw->cave_cache=NULL;
                    return NULL;
                }
            }
        }
        mw->cave_cache->seed = w->opt.seed;
        mw->cave_cache->cfg = *cfg;
    }
    CaveLatticeCache *c = mw->cave_cache;
    if (c->seed != w->opt.seed || c->survey.opt.cave_generation != w->opt.cave_generation ||
        memcmp(&c->cfg, cfg, sizeof(*cfg)) != 0) {
        memset(c->slots, 0, sizeof(c->slots));
        memset(c->river_miss,0,sizeof(c->river_miss));
        memset(c->neighborhoods,0,sizeof(c->neighborhoods));
        c->seed = w->opt.seed;
        c->survey.opt.seed = w->opt.seed;
        c->survey.opt.cave_generation = w->opt.cave_generation;
        c->cfg = *cfg;
    }
    return c;
}

const MacroWorld *qlcg_cave_geology_view(const MacroWorld *w) {
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    CaveLatticeCache *cache=ensure_cache(w,&cfg);
    return cache?&cache->survey:NULL;
}

static bool mountain_relief(const MacroWorld *w, float cx, float cz) {
    float min_h = INFINITY, max_h = -INFINITY;
    static const float off[5][2] = {{0, 0}, {-42, 0}, {42, 0}, {0, -42}, {0, 42}};
    for (int k = 0; k < 5; k++) {
        float h;
        qlcg_cave_sample_ground(w, cx + off[k][0], cz + off[k][1], &h, NULL);
        min_h = fminf(min_h, h);
        max_h = fmaxf(max_h, h);
    }
    return max_h >= 6.0f && max_h - min_h >= 8.0f;
}

static uint32_t site_hash(const MacroWorld *w,int ix,int iz) {
    return qlcg_hash_u32((uint32_t)ix*73856093u ^ (uint32_t)iz*19349663u ^ w->opt.seed);
}
static bool site_center(const MacroWorld *w,int ix,int iz,int wrap_n,float cell_x,float cell_z,
                        float *x,float *z) {
    *x=((float)ix+.5f)*cell_x-(wrap_n>0?.5f*w->circumference:0);
    *z=((float)iz+.5f)*cell_z;
    if(qlcg_world_flat(w)) {
        float half_w=w->circumference*.5f-CAVE_LATTICE_M;
        float half_d=qlcg_world_depth(w)*.5f-CAVE_LATTICE_M;
        return fabsf(*x)<=half_w && fabsf(*z)<=half_d;
    }
    return fabsf(*z)<=qlcg_world_depth(w)*.5f-192;
}

/* 相邻格共享无暗河勘测结果 */
static bool river_site_at(CaveLatticeCache *cache,int ix,int iz,float cx,float cz,float span,
                          uint32_t h,QlcgCave *out) {
    unsigned at=h%CAVE_NEIGHBOR_SLOTS;
    if(cache->river_miss[at].valid && cache->river_miss[at].ix==ix && cache->river_miss[at].iz==iz)return false;
    if(qlcg_cave_river_site(&cache->survey,cx,cz,span,h,out))return true;
    cache->river_miss[at].ix=ix;cache->river_miss[at].iz=iz;cache->river_miss[at].valid=true;
    return false;
}

static bool base_site(CaveLatticeCache *cache,int ix,int iz,int wrap_n,
                      float cell_x,float cell_z,uint32_t h,QlcgCave *out) {
    const MacroWorld *w=&cache->survey;
    const QlcgCaveConfig *cfg=&cache->cfg;
    float cx,cz;
    if(!site_center(w,ix,iz,wrap_n,cell_x,cell_z,&cx,&cz))return false;

    uint32_t roll = qlcg_hash_u32(h ^ 0x43415645u);
    float tunnel_p = qlcg_clampf(cfg->tunnel_chance + cfg->civ_tunnel_density, 0.0f, 0.95f);
    float u0 = (roll & 1023u) / 1024.0f;
    float u1 = ((roll >> 10) & 1023u) / 1024.0f;
    bool modern=w->opt.cave_generation>=QLCG_CAVES_LANDFORMS;
    bool forms=modern && !(qlcg_hash_u32(h^0x464f524du)&1u);
    bool found=modern && river_site_at(cache,ix,iz,cx,cz,cell_x,h,out);
    if (!found && w->opt.cave_generation>=QLCG_CAVES_WATER)
        found=qlcg_cave_wet_site(w,cx,cz,cell_x,h,out);
    if (!found && (u0 < tunnel_p || u1 < cfg->cliff_cave_chance) && mountain_relief(w, cx, cz)) {
        found = (u0 < tunnel_p && build_through_tunnel(w, cfg, cx, cz, roll,out)) ||
            (u1 < cfg->cliff_cave_chance && build_cliff_cave(w, cfg, cx, cz, roll ^ 0x27d4eb2du,out));
    }
    uint32_t gallery_roll = qlcg_hash_u32(h ^ 0x47414c4cu);
    if (!found && (gallery_roll >> 8) / 16777216.0f < cfg->underground_chance)
        found = qlcg_cave_build_underground(w,cfg,cx,cz,qlcg_hash_u32(gallery_roll),out);
    if (!found)return false;
    if (!out->landform && out->kind==CAVE_KIND_UNDERGROUND_TUNNEL &&
        w->opt.cave_generation>=QLCG_CAVES_WATER && qlcg_hash_u32(out->id^0x504f4e44u)%6==0)
        qlcg_cave_pond(out);
    if(forms)qlcg_cave_landform(w,cfg,out);
    return true;
}
static bool pair_site(CaveLatticeCache *cache,int ix,int iz,int wrap_n,
                      float cell_x,float cell_z,bool present,QlcgCave *c) {
    const MacroWorld *w=&cache->survey;
    if(present && (!c->landform || c->seg_count>=QLCG_CAVE_MAX_SEGS || c->landform==CAVE_FORM_FAULT ||
       (c->landform==CAVE_FORM_RIVER && c->secondary_form)))return true;
    int gx=ix-(int)((unsigned)ix&1u),gz=iz-(int)((unsigned)iz&1u);
    uint32_t key=qlcg_hash_u32(site_hash(w,gx,gz)^0x4a4f494eu);
    int nx=ix,nz=iz;
    if(key&1u)nx=gx+(ix==gx);else nz=gz+(iz==gz);
    if(wrap_n && (nx<0 || nx>=wrap_n))return present;
    float peer_x,peer_z;
    if(!site_center(w,nx,nz,wrap_n,cell_x,cell_z,&peer_x,&peer_z))return present;
    uint32_t h=site_hash(w,nx,nz);
    key=qlcg_hash_u32(key^(uint32_t)((key&1u)?iz:ix));
    if(!key)key=1;
    QlcgCave other;
    if(!present) {
        float cx,cz;
        return site_center(w,ix,iz,wrap_n,cell_x,cell_z,&cx,&cz) &&
            river_site_at(cache,nx,nz,peer_x,peer_z,cell_x,h,&other) &&
            qlcg_cave_river_group(w,&other,cx,cz,cell_x,key,c);
    }
    if(qlcg_hash_u32(h^0x464f524du)&1u && c->landform!=CAVE_FORM_RIVER)return true;
    if(base_site(cache,nx,nz,wrap_n,cell_x,cell_z,h,&other)) {
        if(other.landform==CAVE_FORM_RIVER && other.secondary_form)return true;
        if(ix<nx || iz<nz)qlcg_cave_join_neighbor(w,c,&other,key);
        else qlcg_cave_join_neighbor(w,&other,c,key);
    } else if(c->landform==CAVE_FORM_RIVER) {
        qlcg_cave_river_group(w,c,peer_x,peer_z,cell_x,key,&other);
    }
    return true;
}
static const CaveLatticeSlot *lattice_cell_at(CaveLatticeCache *cache,int ix,int iz,int wrap_n,
                                              float cell_x,float cell_z) {
    const MacroWorld *w=&cache->survey;
    if(wrap_n>0)ix=((ix%wrap_n)+wrap_n)%wrap_n;
    uint32_t h=site_hash(w,ix,iz);
    CaveLatticeSlot *slot=&cache->slots[h%CAVE_CACHE_SLOTS];
    if(slot->valid && slot->seed==w->opt.seed && slot->ix==ix && slot->iz==iz)return slot;
    slot->valid=true;slot->seed=w->opt.seed;slot->ix=ix;slot->iz=iz;
    slot->has_cave=base_site(cache,ix,iz,wrap_n,cell_x,cell_z,h,&slot->cave);
    if(w->opt.cave_generation>=QLCG_CAVES_LANDFORMS)
        slot->has_cave=pair_site(cache,ix,iz,wrap_n,cell_x,cell_z,slot->has_cave,&slot->cave);
    if (slot->has_cave) {
        qlcg_cave_bounds(&slot->cave);
        qlcg_cave_ore_place(w,&slot->cave);
    }
    return slot;
}

static float unwrap_dx(const MacroWorld *w, double target_x, double ref_x, int wrap_n) {
    double d = target_x - ref_x;
    if (wrap_n > 0 && w->circumference > 0.0f) d = remainder(d, (double)w->circumference);
    return (float)d;
}

void qlcg_cave_translate(QlcgCave *c,double dx,double dz) {
    for(int s=0;s<qlcg_cave_water_segments(c);s++) {
        QlcgCaveSegment *seg=c->segs+s;
        seg->ax=(float)(seg->ax+dx);seg->bx=(float)(seg->bx+dx);
        seg->az=(float)(seg->az+dz);seg->bz=(float)(seg->bz+dz);
    }
    for(int p=0;p<c->portal_count;p++) {
        c->portal_x[p]=(float)(c->portal_x[p]+dx);
        c->portal_z[p]=(float)(c->portal_z[p]+dz);
    }
    qlcg_cave_bounds(c);
}

double qlcg_cave_lattice_width(const MacroWorld *w,int *wrap) {
    *wrap=qlcg_world_flat(w)?0:(int)fmaxf(1,roundf(w->circumference/CAVE_LATTICE_M));
    return *wrap?w->circumference/(float)*wrap:CAVE_LATTICE_M;
}

static bool forced_source_site(CaveLatticeCache *cache,int ix,int iz,int wrap,float span,QlcgCave *out) {
    const MacroWorld *w=&cache->survey;
    float x,z;
    if(!site_center(w,ix,iz,wrap,span,CAVE_LATTICE_M,&x,&z) || !mountain_relief(w,x,z))return false;
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    uint32_t seed=qlcg_hash_u32(site_hash(w,ix,iz)^0x53505247u);
    float best=0,px=0,pz=0,level=0,ux=0,uz=0;
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) {
        float sx=x+32*i,sz=z+32*j,ground,water,dx,dz;
        sample_grad(w,sx,sz,4,&ground,&water,&dx,&dz);
        float slope=hypotf(dx,dz);
        if(slope<.22f || ground<=fmaxf(0,water)+.9f || qlcg_cave_portal_reserved(w,sx,sz))continue;
        dx/=slope;dz/=slope;
        float high,low,cover;
        qlcg_cave_sample_ground(w,sx+40*dx,sz+40*dz,&high,NULL);
        qlcg_cave_sample_ground(w,sx-40*dx,sz-40*dz,&low,NULL);
        qlcg_cave_sample_ground(w,sx+15*dx,sz+15*dz,&cover,NULL);
        float relief=high-low,share=(ground-low)/fmaxf(1,relief);
        float score=fminf(1.5f,slope)+.012f*relief-.55f*fabsf(.5f-share);
        if(relief<12 || share<.24f || share>.76f || cover<ground+4.2f || score<=best)continue;
        best=score;px=sx;pz=sz;level=ground;ux=dx;uz=dz;
    }
    if(best<=0)return false;
    float ry=1.95f,rx=3.35f+(seed&7u)*.11f,base=level-.84f*ry-.16f;
    *out=(QlcgCave){.id=seed,.kind=CAVE_KIND_CLIFF_CAVE,.seg_count=2,.portal_count=1,
        .portal_x={px},.portal_y={level},.portal_z={pz},.portal_r={rx+1.8f}};
    out->segs[0]=(QlcgCaveSegment){
        .ax=px-1.8f*ux,.ay=base,.az=pz-1.8f*uz,.bx=px+13*ux,.by=base+.19f,.bz=pz+13*uz,
        .rx=rx,.ry=ry,.floor_flat=.92f,.noise_amp=.20f,.sky_a=1,.sky_b=.25f,.portal_mask=1
    };
    out->segs[1]=(QlcgCaveSegment){
        .ax=out->segs[0].bx,.ay=out->segs[0].by,.az=out->segs[0].bz,
        .bx=px+22*ux,.by=base+.46f,.bz=pz+22*uz,
        .rx=rx*.90f,.ry=ry,.floor_flat=.90f,.noise_amp=.25f,.sky_a=.25f,.sky_b=.08f
    };
    for(int i=-1;i<=1;i++){
        float floor;
        qlcg_cave_sample_ground(w,out->segs[1].bx+i*rx*uz,out->segs[1].bz-i*rx*ux,&floor,NULL);
        if(floor<base+2*ry+cfg.min_cover_m)return false;
    }
    qlcg_cave_landform(w,&cfg,out);
    qlcg_cave_bounds(out);
    qlcg_cave_ore_place(w,out);
    return true;
}

bool qlcg_cave_source_site(const MacroWorld *w,int ix,int iz,int owner,bool create,QlcgCave *out) {
    int wrap;
    float span=(float)qlcg_cave_lattice_width(w,&wrap),x,z;
    if(wrap)ix=(ix%wrap+wrap)%wrap;
    if(!site_center(w,ix,iz,wrap,span,CAVE_LATTICE_M,&x,&z) ||
       qlcg_world_cell_at_wxz(w,x,z)!=owner)return false;
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    CaveLatticeCache *cache=ensure_cache(w,&cfg);
    if(!cache)return false;
    const CaveLatticeSlot *slot=lattice_cell_at(cache,ix,iz,wrap,span,CAVE_LATTICE_M);
    if(!create && slot->has_cave) {
        *out=slot->cave;
        return true;
    }
    return create && !slot->has_cave && forced_source_site(cache,ix,iz,wrap,span,out);
}

static const QlcgCave *cave_at(const MacroWorld *w,CaveLatticeCache *cache,int ix,int iz,
                              int wrap,float span,QlcgCave *wet) {
    if(wrap)ix=(ix%wrap+wrap)%wrap;
    const CaveLatticeSlot *slot=lattice_cell_at(cache,ix,iz,wrap,span,CAVE_LATTICE_M);
    const QlcgCave *base=slot->has_cave?&slot->cave:NULL;
    float x,z;
    if(!site_center(&cache->survey,ix,iz,wrap,span,CAVE_LATTICE_M,&x,&z))return base;
    int cell=qlcg_world_cell_at_wxz(w,x,z);
    if(!qlcg_cave_source_candidate(w,cell))return base;
    if(base){*wet=*base;base=wet;}
    const SourceRiverNetwork *network=qlcg_source_network(w,cell,1);
    for(int i=0;network && i<network->source_count;i++) {
        const RiverSource *source=network->sources+i;
        const CaveSourceOrigin *o=&source->cave;
        if(!o->form || o->ix!=ix || o->iz!=iz)continue;
        if(o->generated) {
            if(!forced_source_site(cache,ix,iz,wrap,span,wet))return base;
        }else if(!base)return NULL;
        if(wet->id!=o->cave_id || o->portal>=wet->portal_count || wet->seg_count>=QLCG_CAVE_MAX_SEGS)
            return base;
        wet->spring_outlet=(uint8_t)(o->portal+1);
        wet->river_flow=(float)source->discharge;
        wet->spring_head=o->head;
        wet->river_outlet=(QlcgCaveRiverPort){cell,i+1,0,o->by+o->depth,o->by,WATER_KIND_RIVER};
        wet->segs[wet->seg_count]=(QlcgCaveSegment){
            .ax=o->ax,.ay=o->ay,.az=o->az,.bx=o->bx,.by=o->by,.bz=o->bz,
            .ry=fmaxf(1.f,(o->head-o->ay)*.5f),.water_kind=CAVE_WATER_SLOPE,
            .water_a=fmaxf(o->by+o->depth,o->ay+o->depth),.water_b=o->by+o->depth,
            .water_half_width=o->half_width
        };
        return wet;
    }
    return base;
}

bool qlcg_cave_lattice_sample(const MacroWorld *w,int ix,int iz,QlcgCave *out) {
    if(!w->cave_geology || !w->opt.cave_generation)return false;
    int wrap;float span=(float)qlcg_cave_lattice_width(w,&wrap);
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    CaveLatticeCache *cache=ensure_cache(w,&cfg);
    if(!cache)return false;
    const QlcgCave *c=cave_at(w,cache,ix,iz,wrap,span,out);
    if(!c)return false;
    if(c!=out)*out=*c;
    return true;
}
void qlcg_cave_visit(const MacroWorld *w,double x0,double z0,double x1,double z1,
                     bool works,QlcgCaveVisitor visit,void *context) {
    if(!w || !visit || x0>x1 || z0>z1 || !isfinite(x0+x1+z0+z1) || w->circumference<=0)return;
    if(w->opt.cave_generation && w->cave_geology) {
        int wrap;double cell=qlcg_cave_lattice_width(w,&wrap);
        double offset=wrap?w->circumference*.5:0,mid=(x0+x1)*.5;
        int first=(int)floor((x0+offset)/cell)-1,last=(int)floor((x1+offset)/cell)+1;
        if(wrap && last-first>=wrap)last=first+wrap-1;
        int top=(int)floor(z0/CAVE_LATTICE_M)-1,bottom=(int)floor(z1/CAVE_LATTICE_M)+1;
        QlcgCaveConfig cfg=qlcg_cave_default_config();
        CaveLatticeCache *cache=ensure_cache(w,&cfg);
        for(int iz=top;cache && iz<=bottom;iz++)for(int ix=first;ix<=last;ix++) {
            QlcgCave copy;
            const QlcgCave *c=cave_at(w,cache,ix,iz,wrap,(float)cell,&copy);
            if(!c)continue;
            double origin=(c->max_x+(double)c->min_x)*.5;
            double shift=wrap?round((mid-origin)/w->circumference)*w->circumference:0;
            if(c->max_x+shift<x0 || c->min_x+shift>x1 || c->max_z<z0 || c->min_z>z1)continue;
            if(c!=&copy)copy=*c;
            if(shift)qlcg_cave_translate(&copy,shift,0);
            visit(&copy,context);
        }
    }
    if(works && w->cave_works) {
        qlcg_cave_visit_works(w,x0,z0,x1,z1,visit,context);
        qlcg_cave_hand_portals(w,x0,z0,x1,z1,visit,context);
    }
}

static void mark_portal_cutout(QlcgChunkCaves *cc, const RegionData *reg) {
    enum { UNTESTED, CLOSED, OPEN };
    uint8_t corners[CHUNK_CELLS+1][CHUNK_CELLS+1] = {{UNTESTED}};
    cc->has_cutout = false;
    memset(cc->portal_cutout, 0, sizeof(cc->portal_cutout));
    for (int z = 0; z < CHUNK_CELLS; z++) {
        for (int x = 0; x < CHUNK_CELLS; x++) {
            float x0 = (float)x * 2.0f - 16.0f, z0 = (float)z * 2.0f - 16.0f;
            float x1 = x0 + 2.0f, z1 = z0 + 2.0f;
            int i00 = (z + 1) * reg->width + (x + 1);
            int i10 = i00 + 1, i01 = i00 + reg->width, i11 = i01 + 1;
            float h00 = reg->heights[i00], h10 = reg->heights[i10];
            float h01 = reg->heights[i01], h11 = reg->heights[i11];
            if (fminf(fminf(h00,h10),fminf(h01,h11)) > cc->max_y + 3.0f ||
                fmaxf(fmaxf(h00,h10),fmaxf(h01,h11)) < cc->min_y - 3.0f) continue;
            const float heights[2][2] = {{h00,h10},{h01,h11}};
            unsigned open = 0;
            for (int dz = 0; dz < 2; dz++) for (int dx = 0; dx < 2; dx++) {
                uint8_t *corner = &corners[z+dz][x+dx];
                if (*corner == UNTESTED) {
                    float cav = qlcg_cave_cavity_at(reg, x0+2*dx, heights[dz][dx], z0+2*dz, NULL);
                    *corner = cav > -0.15f ? OPEN : CLOSED;
                }
                if (*corner == OPEN) open |= 1u << (2*dz+dx);
            }
            const float center[2][3] = {
                {(2*x0+x1)/3, (h00+h01+h10)/3, (2*z0+z1)/3},
                {(x0+2*x1)/3, (h10+h01+h11)/3, (z0+2*z1)/3}
            };
            const unsigned triangle_corners[2] = {0x7u, 0xeu};
            for (int side = 0; side < 2; side++) {
                bool cut = (open & triangle_corners[side]) ||
                    qlcg_cave_cavity_at(reg, center[side][0], center[side][1], center[side][2], NULL) > -0.15f;
                if (cut) {
                    cc->portal_cutout[z * CHUNK_CELLS + x] |= (uint8_t)(1u << side);
                    cc->has_cutout = true;
                }
            }
        }
    }
}

QlcgChunkCaves *qlcg_chunk_caves_build(const MacroWorld *w, const RegionData *reg, const QlcgCaveConfig *cfg) {
    if (!w || !reg ||
        w->columns < 1 || w->rows < 1 || !(w->circumference > 0.0f)) return NULL;
    QlcgCaveConfig conf = cfg ? *cfg : qlcg_cave_default_config();
    double lx = reg->center_x, lz = reg->center_z;
    const MacroWorld *owner = qlcg_world_flat(w) ? qlcg_infinite_resolve(w, reg->center_x, reg->center_z, &lx, &lz) : w;
    if (!owner || (!owner->opt.cave_generation && !owner->cave_works)) return NULL;

    int wrap_n = (!qlcg_world_flat(owner) && owner->circumference > 0.0f)
               ? (int)fmaxf(1.0f, roundf(owner->circumference / (float)CAVE_LATTICE_M)) : 0;
    float cell_x = wrap_n > 0 ? owner->circumference / (float)wrap_n : (float)CAVE_LATTICE_M;
    float cell_z = (float)CAVE_LATTICE_M;
    double wx_ref = wrap_n > 0 ? remainder(lx, (double)owner->circumference) : lx;
    int base_ix = (int)floor((wx_ref + (wrap_n > 0 ? 0.5 * owner->circumference : 0.0)) / cell_x);
    int base_iz = (int)floor(lz / cell_z);

    QlcgCave found[QLCG_CAVE_CHUNK_MAX];
    int count = 0;
    CaveLatticeCache *cache=owner->opt.cave_generation?ensure_cache(owner,&conf):NULL;
    CaveNeighborhood *area=cache?&cache->neighborhoods[site_hash(owner,base_ix,base_iz)%CAVE_NEIGHBOR_SLOTS]:NULL;
    uint16_t candidates=0x1ff;
    if(area && area->valid && area->ix==base_ix && area->iz==base_iz)candidates=area->candidates;
    for (int dz = -1; cache && candidates && dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        if (count >= QLCG_CAVE_CHUNK_MAX) break;
        uint16_t bit=(uint16_t)(1u<<((dz+1)*3+dx+1));
        if(!(candidates & bit))continue;
        QlcgCave wet;
        const QlcgCave *cv=cave_at(owner,cache,base_ix+dx,base_iz+dz,wrap_n,cell_x,&wet);
        if(!cv){candidates&=(uint16_t)~bit;continue;}
        float half = 0.5f * (cv->max_x - cv->min_x);
        float center = unwrap_dx(owner, (double)cv->min_x + half, wx_ref, wrap_n);
        if (fabsf(center) > half + 22.0f || cv->max_z < lz-22.0 || cv->min_z > lz+22.0) continue;
        QlcgCave local = *cv;
        for (int k = 0; k < qlcg_cave_water_segments(&local); k++) {
            local.segs[k].ax = unwrap_dx(owner, cv->segs[k].ax, wx_ref, wrap_n);
            local.segs[k].bx = unwrap_dx(owner, cv->segs[k].bx, wx_ref, wrap_n);
            local.segs[k].az = (float)(cv->segs[k].az - lz);
            local.segs[k].bz = (float)(cv->segs[k].bz - lz);
        }
        for (int p = 0; p < local.portal_count; p++) {
            local.portal_x[p] = unwrap_dx(owner, cv->portal_x[p], wx_ref, wrap_n);
            local.portal_z[p] = (float)(cv->portal_z[p] - lz);
        }
        qlcg_cave_bounds(&local);
        if (local.max_x < -21.0f || local.min_x > 21.0f || local.max_z < -21.0f || local.min_z > 21.0f)
            continue;
        found[count++] = local;
    }
    if(area)*area=(CaveNeighborhood){base_ix,base_iz,candidates,true};
    QlcgChunkCaves *cc=qlcg_cave_work_chunk(owner,wx_ref,lz,found,count);
    if (!cc) return NULL;
    RegionData temp = *reg;
    temp.caves = cc;
    if (reg->heights && reg->width == QLCG_CHUNK_GRID && reg->height == QLCG_CHUNK_GRID)
        mark_portal_cutout(cc, &temp);
    if (cc->has_cutout) cc->buried_only = false;
    return cc;
}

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
