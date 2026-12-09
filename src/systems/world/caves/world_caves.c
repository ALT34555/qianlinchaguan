#include "systems/world/surface/surface_worker.h"
#include "world_caves_internal.h"
#include "cave_ore.h"
#include "cave_sites_internal.h"
#include "cave_works.h"
#include "systems/world/planet_macro.h"
#include "systems/world/world_coords.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/surface/surface_sample.h"
#include "systems/world/world_infinite.h"
#include "systems/world/surface/surface_detail.h"
#include "systems/world/surface/surface_islands.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/hydrology/hydrology_oxbow.h"
#include "systems/world/hydrology/hydrology_archive.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CAVE_CACHE_SLOTS = 2048, CAVE_NEIGHBOR_SLOTS = 256, CAVE_RESERVED_HASH = 4096 };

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
    int reserved_count, river_count, reserved_norm_count;

    struct { int x, z; } reserved[MAX_FACTIONS];
    struct { int x, z; } reserved_norm[MAX_FACTIONS];
    uint16_t reserved_buckets[CAVE_RESERVED_HASH];
    double *flow;
    float *field[BED_FIELD_COUNT];
    uint8_t *water;
} CaveGeology;

static int wrap_reserved_x(const MacroWorld *w,int cx) {
    if (!qlcg_world_flat(w) && w->equator_chunks>0)
        return ((cx%w->equator_chunks)+w->equator_chunks)%w->equator_chunks;
    return cx;
}

static unsigned reserved_hash_key(int cx,int cz) {
    return qlcg_hash_u32((uint32_t)cx^qlcg_hash_u32((uint32_t)cz))&(CAVE_RESERVED_HASH-1);
}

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
    g->reserved_norm_count=0;
    memset(g->reserved_buckets,0,sizeof(g->reserved_buckets));
    for (int i = 0; i < w->faction_count; ++i) {
        if (!w->factions[i].active) continue;
        int slot = g->reserved_count++;
        g->reserved[slot].x = w->factions[i].cx;
        g->reserved[slot].z = w->factions[i].cz;
        int rx=wrap_reserved_x(w,w->factions[i].cx),rz=w->factions[i].cz;
        unsigned at=reserved_hash_key(rx,rz);
        bool exists=false;
        while (g->reserved_buckets[at]) {
            int idx=(int)g->reserved_buckets[at]-1;
            if (g->reserved_norm[idx].x==rx && g->reserved_norm[idx].z==rz) { exists=true; break; }
            at=(at+1)&(CAVE_RESERVED_HASH-1);
        }
        if (!exists) {
            int idx=g->reserved_norm_count++;
            g->reserved_norm[idx].x=rx;
            g->reserved_norm[idx].z=rz;
            g->reserved_buckets[at]=(uint16_t)(idx+1);
        }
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


bool qlcg_cave_portal_reserved(const MacroWorld *w, float wx, float wz) {
    const CaveGeology *g = w->cave_geology;
    if (!g || !g->reserved_norm_count) return false;
    int cx = wrap_reserved_x(w, (int)floorf(wx / (float)CHUNK_SIZE));
    int cz = (int)floorf(wz / (float)CHUNK_SIZE);
    unsigned at = reserved_hash_key(cx, cz);
    while (g->reserved_buckets[at]) {
        int idx = (int)g->reserved_buckets[at] - 1;
        if (g->reserved_norm[idx].x == cx && g->reserved_norm[idx].z == cz) return true;
        at = (at + 1) & (CAVE_RESERVED_HASH - 1);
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

    bool forms=!(qlcg_hash_u32(h^0x464f524du)&1u);
    bool found=river_site_at(cache,ix,iz,cx,cz,cell_x,h,out);
    if (!found)
        found=qlcg_cave_wet_site(w,cx,cz,cell_x,h,out);
    if (!found && (u0 < tunnel_p || u1 < cfg->cliff_cave_chance) && mountain_relief(w, cx, cz)) {
        found = (u0 < tunnel_p && qlcg_cave_build_through_tunnel(w, cfg, cx, cz, roll,out)) ||
            (u1 < cfg->cliff_cave_chance && qlcg_cave_build_cliff_cave(w, cfg, cx, cz, roll ^ 0x27d4eb2du,out));
    }
    uint32_t gallery_roll = qlcg_hash_u32(h ^ 0x47414c4cu);
    if (!found && (gallery_roll >> 8) / 16777216.0f < cfg->underground_chance)
        found = qlcg_cave_build_underground(w,cfg,cx,cz,qlcg_hash_u32(gallery_roll),out);
    if (!found)return false;
    if (!out->landform && out->kind==CAVE_KIND_UNDERGROUND_TUNNEL &&
        qlcg_hash_u32(out->id^0x504f4e44u)%6==0)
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
    if(w->opt.cave_generation)
        slot->has_cave=pair_site(cache,ix,iz,wrap_n,cell_x,cell_z,slot->has_cave,&slot->cave);
    if (slot->has_cave) {
        qlcg_cave_bounds(&slot->cave);
        qlcg_cave_ore_place(w,&slot->cave);
    }
    return slot;
}

static float unwrap_dx(const MacroWorld *w, double target_x, double ref_x, int wrap_n) {
    (void)wrap_n;
    double d = qlcg_world_dx_d(w, target_x - ref_x);
    (void)0;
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

static bool forced_source_site_mode(CaveLatticeCache *cache,int ix,int iz,int wrap,float span,
                                   bool skip_ore,QlcgCave *out) {
    const MacroWorld *w=&cache->survey;
    float x,z;
    if(!site_center(w,ix,iz,wrap,span,CAVE_LATTICE_M,&x,&z) || !mountain_relief(w,x,z))return false;
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    uint32_t seed=qlcg_hash_u32(site_hash(w,ix,iz)^0x53505247u);
    float best=0,px=0,pz=0,level=0,ux=0,uz=0;
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) {
        float sx=x+32*i,sz=z+32*j,ground,water,dx,dz;
        qlcg_cave_sample_grad(w,sx,sz,4,&ground,&water,&dx,&dz);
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
    if(!skip_ore) qlcg_cave_ore_place(w,out);
    return true;
}

static bool forced_source_site(CaveLatticeCache *cache,int ix,int iz,int wrap,float span,QlcgCave *out) {
    return forced_source_site_mode(cache,ix,iz,wrap,span,false,out);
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

static const QlcgCave *cave_at_mode(const MacroWorld *w,CaveLatticeCache *cache,int ix,int iz,
                                   int wrap,float span,QlcgCave *wet,bool ore_only) {
    if(wrap)ix=(ix%wrap+wrap)%wrap;
    const CaveLatticeSlot *slot=lattice_cell_at(cache,ix,iz,wrap,span,CAVE_LATTICE_M);
    const QlcgCave *base=slot->has_cave?&slot->cave:NULL;
    if(ore_only && base)return base;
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

static const QlcgCave *cave_at(const MacroWorld *w,CaveLatticeCache *cache,int ix,int iz,
                              int wrap,float span,QlcgCave *wet) {
    return cave_at_mode(w,cache,ix,iz,wrap,span,wet,false);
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

void qlcg_cave_lattice_range(const MacroWorld *w,double x0,double z0,double x1,double z1,
                             int *wrap,double *cell,int *first,int *last,int *top,int *bottom) {
    int wr=0;
    double c=qlcg_cave_lattice_width(w,&wr);
    double offset=wr?w->circumference*.5:0;
    int f=(int)floor((x0+offset)/c)-1,l=(int)floor((x1+offset)/c)+1;
    if(wr && l-f>=wr)l=f+wr-1;
    *wrap=wr; *cell=c; *first=f; *last=l;
    *top=(int)floor(z0/CAVE_LATTICE_M)-1;
    *bottom=(int)floor(z1/CAVE_LATTICE_M)+1;
}

void qlcg_cave_lattice_prewarm(const MacroWorld *w,int ix,int iz) {
    if(!w || !w->opt.cave_generation || !w->cave_geology || w->circumference<=0)return;
    int wrap;float span=(float)qlcg_cave_lattice_width(w,&wrap),x,z;
    if(wrap)ix=(ix%wrap+wrap)%wrap;
    if(!site_center(w,ix,iz,wrap,span,CAVE_LATTICE_M,&x,&z))return;
    int cell=qlcg_world_cell_at_wxz(w,x,z);
    if(qlcg_cave_source_candidate(w,cell)) qlcg_source_network(w,cell,1);
}

static void visit_lattice(const MacroWorld *w,double x0,double z0,double x1,double z1,
                          bool ore_only,QlcgCaveVisitor visit,void *context) {
    int wrap,first,last,top,bottom;double cell;
    qlcg_cave_lattice_range(w,x0,z0,x1,z1,&wrap,&cell,&first,&last,&top,&bottom);
    double mid=(x0+x1)*.5;
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    CaveLatticeCache *cache=ensure_cache(w,&cfg);
    for(int iz=top;cache && iz<=bottom;iz++)for(int ix=first;ix<=last;ix++) {
        QlcgCave copy;
        const QlcgCave *c=cave_at_mode(w,cache,ix,iz,wrap,(float)cell,&copy,ore_only);
        if(!c)continue;
        double origin=(c->max_x+(double)c->min_x)*.5;
        double shift=wrap?round((mid-origin)/w->circumference)*w->circumference:0;
        if(c->max_x+shift<x0 || c->min_x+shift>x1 || c->max_z<z0 || c->min_z>z1)continue;
        if(c!=&copy)copy=*c;
        if(shift)qlcg_cave_translate(&copy,shift,0);
        visit(&copy,context);
    }
}

void qlcg_cave_visit_ore(const MacroWorld *w,double x0,double z0,double x1,double z1,
                         QlcgCaveVisitor visit,void *context) {
    if(!w || !visit || x0>x1 || z0>z1 || !isfinite(x0+x1+z0+z1) || w->circumference<=0)return;
    if(w->opt.cave_generation && w->cave_geology)
        visit_lattice(w,x0,z0,x1,z1,true,visit,context);
}

static void fill_ore_summary(const QlcgCave *c,QlcgCaveOreSummary *out) {
    out->min_x=c->min_x; out->min_z=c->min_z;
    out->max_x=c->max_x; out->max_z=c->max_z;
    out->portal_count=c->portal_count<2?c->portal_count:2;
    for(int i=0;i<out->portal_count;i++) {
        out->portal_x[i]=c->portal_x[i];
        out->portal_z[i]=c->portal_z[i];
    }
}

bool qlcg_cave_lattice_ore_summary(const MacroWorld *w,int ix,int iz,QlcgCaveOreSummary *out) {
    if(!w || !out || !w->opt.cave_generation || !w->cave_geology || w->circumference<=0)return false;
    int wrap;float span=(float)qlcg_cave_lattice_width(w,&wrap);
    if(wrap)ix=(ix%wrap+wrap)%wrap;
    QlcgCaveConfig cfg=qlcg_cave_default_config();
    CaveLatticeCache *cache=ensure_cache(w,&cfg);
    if(!cache)return false;
    const MacroWorld *survey=&cache->survey;
    uint32_t h=site_hash(survey,ix,iz);
    const CaveLatticeSlot *slot=&cache->slots[h%CAVE_CACHE_SLOTS];
    if(slot->valid && slot->seed==survey->opt.seed && slot->ix==ix && slot->iz==iz) {
        if(slot->has_cave) {
            const QlcgCave *c=&slot->cave;
            for(int i=0;i<c->seg_count;i++) if(c->segs[i].ore_count) { fill_ore_summary(c,out); return true; }
            return false;
        }
    } else {
        QlcgCave raw;
        bool has_cave=base_site(cache,ix,iz,wrap,span,CAVE_LATTICE_M,h,&raw);
        if(survey->opt.cave_generation)
            has_cave=pair_site(cache,ix,iz,wrap,span,CAVE_LATTICE_M,has_cave,&raw);
        if(has_cave) {
            if(!raw.portal_count)return false;
            qlcg_cave_bounds(&raw);
            if(!qlcg_cave_ore_has_any(survey,&raw))return false;
            fill_ore_summary(&raw,out);
            return true;
        }
    }
    float x,z;
    if(!site_center(survey,ix,iz,wrap,span,CAVE_LATTICE_M,&x,&z))return false;
    int cell=qlcg_world_cell_at_wxz(w,x,z);
    if(!qlcg_cave_source_candidate(w,cell))return false;
    const SourceRiverNetwork *network=qlcg_source_network(w,cell,1);
    for(int i=0;network && i<network->source_count;i++) {
        const CaveSourceOrigin *o=&network->sources[i].cave;
        if(!o->form || o->ix!=ix || o->iz!=iz)continue;
        if(!o->generated)return false;
        QlcgCave wet;
        if(!forced_source_site_mode(cache,ix,iz,wrap,span,true,&wet))return false;
        if(wet.id!=o->cave_id || o->portal>=wet.portal_count || wet.seg_count>=QLCG_CAVE_MAX_SEGS)return false;
        if(!qlcg_cave_ore_has_any(survey,&wet))return false;
        fill_ore_summary(&wet,out);
        return true;
    }
    return false;
}

void qlcg_cave_visit(const MacroWorld *w,double x0,double z0,double x1,double z1,
                     bool works,QlcgCaveVisitor visit,void *context) {
    if(!w || !visit || x0>x1 || z0>z1 || !isfinite(x0+x1+z0+z1) || w->circumference<=0)return;
    if(w->opt.cave_generation && w->cave_geology)
        visit_lattice(w,x0,z0,x1,z1,false,visit,context);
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
