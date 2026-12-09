#include "terrain_props.h"
#include "terrain_prop_batches.h"
#include "terrain_visibility.h"
#include "terrain_metrics.h"
#include "terrain_settlement.h"
#include "core/dev_tools.h"
#include "core/math_util.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/surface/world_delta.h"
#include "systems/model/plants/plant_material.h"
#include "systems/model/rocks/rock_material.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void prop_cache_free(TerrainRenderer *tr) {
    struct TerrainPropCache *p=tr->prop_cache;if(!p)return;
    for(int i=0;i<QLCG_STREAM_CAP;i++){free(p->chunks[i].plants);free(p->chunks[i].rocks);}
    free(p->contacts);
    free(p->trees);free(p->rocks);free(p->cross);free(p->bill);free(p->keys);free(p->instances);free(p);tr->prop_cache=NULL;
}
void qlcg_terrain_props_reset(TerrainRenderer *tr) {
    prop_cache_free(tr);
    for(int k=0;k<2;k++)for(int i=0;i<QL_VIEW_COUNT;i++)qlcg_instance_view_free(&tr->far_views[k][i]);
    for(int i=0;i<2;i++){free(tr->far_source[i]);free(tr->far_visible[i]);tr->far_source[i]=tr->far_visible[i]=NULL;tr->far_cpu_cap[i]=tr->far_cached_count[i]=0;tr->far_version[i]++;}
    tr->props_revision = 0;
    tr->props_contact_revision++;
    tr->props_ms = 0.0;
    tr->probe_plant_radius=0;
    tr->tree_inst_count = tr->rock_inst_count = tr->flag_inst_count = 0;
    for (int i = 0; i < tr->plant_batch_count; i++) tr->plants[i].inst_count = 0;
    for (int i = 0; i < tr->rock_batch_count; i++) tr->rocks[i].inst_count = 0;
    tr->plant_inst_total = 0;
    tr->rock_inst_total = 0;
    tr->far_cross_count = 0;
    tr->far_bill_count = 0;
    if(tr->far_fade)memset(tr->far_fade,0,(size_t)tr->far_fade_cap*sizeof(*tr->far_fade));
    tr->far_fade_dead = 0;
    tr->far_fade_gen = 0;
}

static bool in_radius(const RegionStream *st, const RegionData *c, int radius) {
    int dx = c->center_cx - st->center_cx, dz = c->center_cz - st->center_cz;
    return dx*dx + dz*dz <= (radius+0.5f)*(radius+0.5f);
}

static int nearby_cave_rocks_start(const RegionStream *st,const RegionData *c) {
    int i=c->rock_count;
    if(in_radius(st,c,1))while(i>0) {
        int model=c->rocks[i-1].archetype;
        if(!c->rocks[i-1].cave_gravel && qlcg_ore_rock_index(model)<0 && qlcg_speleothem_index(model)<0)break;
        i--;
    }
    return i;
}

/* 区块风等级：天气等级与事件狂风取大 */
static int chunk_wind_level(const TerrainRenderer *tr,const RegionData *c,const MacroWorld *w) {
    if (!c || !c->temperatures || c->width <= 0 || c->height <= 0) return 0;
    int idx = (c->height / 2) * c->width + c->width / 2;
    float temp = c->temperatures[idx];
    int eq=w?w->equator_chunks:0;
    ChunkWeather cw = qlcg_sample_chunk_weather(&tr->weather_sys, tr->weather_unix_ms,
                                                c->center_cx, c->center_cz, temp, eq);
    int lv = qlcg_natural_physics_level(cw.weather_id);
    if (tr->wind_strength >= 2.0f) { if (lv < 5) lv = 5; }
    else if (tr->wind_strength >= 1.0f) { if (lv < 4) lv = 4; }
    return lv;
}

/* 远景稳定抽稀：区块坐标与序号定取舍 */
static bool far_keep(const RegionData *c, int j, int step) {
    uint32_t h = qlcg_hash_u32((uint32_t)c->center_cx * 73856093u ^
                               (uint32_t)c->center_cz * 19349663u ^
                               ((uint32_t)j + 1u) * 2654435761u);
    return h % (uint32_t)step == 0;
}

static PropBands plant_bands(const TerrainRenderer *tr, const RegionData *c, int j,
                             float px, float pz, float detail_r2, float cross_r2, float wide_r2) {
    const PropInstance *p = &c->trees[j];
    float dx = c->center_x + p->x - px, dz = c->center_z + p->z - pz;
    float d2 = dx * dx + dz * dz;
    if (!qlcg_plant_uses_sprite(p->category))
        return (PropBands){.near3d = d2 <= QLCG_PROP_NEAR_M * QLCG_PROP_NEAR_M};
    if (detail_r2 > 0.0f && d2 <= detail_r2)
        return (PropBands){.near3d = true};
    PropUvRect uv;
    if (!qlcg_prop_sprites_plant_form_uv(&tr->sprites, p->species, p->visual_season, p->hanging, &uv)) {
        bool wide = p->category == PLANT_CAT_SHU || p->category == PLANT_CAT_GUAN;
        float fallback = wide ? QLCG_PROP_FULL_CHUNKS * CHUNK_SIZE : QLCG_PROP_NEAR_M;
        return (PropBands){.near3d = d2 <= fallback * fallback};
    }
    if (d2 <= cross_r2) return (PropBands){.cross = true};
    return (PropBands){.bill = far_keep(c, j, d2 <= wide_r2 ? 1 : 2)};
}

static PropBands rock_bands(const TerrainRenderer *tr, const RegionData *c, int j,
                            float px, float pz, float full_r2, float cross_start_r2,
                            float cross_r2, float wide_r2, bool simple) {
    PropBands b = { false, false, false };
    const PropInstance *p = &c->rocks[j];
    float dx = c->center_x + p->x - px, dz = c->center_z + p->z - pz;
    float d2 = dx * dx + dz * dz;
    if(p->cave_gravel)return (PropBands){.near3d=d2<=32.f*32.f};
    if(qlcg_speleothem_index(p->archetype)>=0)
        return (PropBands){.near3d=d2<=QLCG_PROP_NEAR_M*QLCG_PROP_NEAR_M};
    b.near3d = d2 <= full_r2;
    if (simple) return b;
    PropUvRect uv;
    if (!qlcg_prop_sprites_rock_uv(&tr->sprites, p->archetype, tr->plant_season, &uv))
        return b;
    if (d2 > cross_start_r2 && d2 <= cross_r2) b.cross = true;
    else if (d2 > cross_r2 && far_keep(c, j + c->tree_count, d2 <= wide_r2 ? 1 : 2)) b.bill = true;
    return b;
}

/* 两批远景实例上传 */
static void upload_far_props(TerrainRenderer *tr, const FarPropInst *cross, int nc,
                             const FarPropInst *bill, int nb) {
    const FarPropInst *input[2]={cross,bill};int counts[2]={nc,nb};
    for(int i=0;i<2;i++) {
        if(counts[i]>tr->far_cpu_cap[i]) {
            int cap=counts[i]+counts[i]/2+32;
            void *source=malloc((size_t)cap*sizeof(FarPropInst)),*visible=malloc((size_t)cap*sizeof(FarPropInst));
            if(!source||!visible){free(source);free(visible);return;}
            free(tr->far_source[i]);free(tr->far_visible[i]);tr->far_source[i]=source;tr->far_visible[i]=visible;tr->far_cpu_cap[i]=cap;
        }
        if(counts[i]!=tr->far_cached_count[i]||
           (counts[i]&&memcmp(tr->far_source[i],input[i],(size_t)counts[i]*sizeof(FarPropInst)))) {
            if(counts[i])memcpy(tr->far_source[i],input[i],(size_t)counts[i]*sizeof(FarPropInst));
            tr->far_cached_count[i]=counts[i];tr->far_version[i]++;
        }
    }
    tr->far_cross_count=nc;tr->far_bill_count=nb;

}

/* 远景实例 key：区块+序号+类型，稳定跨分带 */
static unsigned long long far_fade_key(int32_t cx, int32_t cz, int j, int kind) {
    unsigned long long h = 1469598103934665603ull;
    uint32_t v[4] = { (uint32_t)cx, (uint32_t)cz, (uint32_t)j, (uint32_t)kind };
    for (int i = 0; i < 4; i++)
        for (int b = 0; b < 4; b++) { h ^= (v[i] >> (b * 8)) & 0xFFu; h *= 1099511628211ull; }
    return h ? h : 1ull;
}

/* 表项：key 0 空、1 墓碑；按代清理 */
static bool far_fade_rehash(TerrainRenderer *tr, int cap) {
    PropFadeEnt *old = tr->far_fade;
    int old_cap = tr->far_fade_cap;
    if(cap<old_cap)cap=old_cap;
    PropFadeEnt *table = (PropFadeEnt *)calloc((size_t)cap, sizeof(PropFadeEnt));
    if (!table) return false;
    uint32_t mask = (uint32_t)cap - 1u;
    for (int i = 0; i < old_cap; i++) {
        if (old[i].key <= 1ull) continue;
        uint32_t j = (uint32_t)old[i].key & mask;
        while (table[j].key) j = (j + 1u) & mask;
        table[j] = old[i];
    }
    tr->far_fade = table;
    tr->far_fade_cap = cap;
    tr->far_fade_dead = 0;
    free(old);
    return true;
}

static void far_fade_reset(TerrainRenderer *tr, int count) {
    int need = 64;
    while (need < count * 2) need <<= 1;
    if(tr->far_fade_cap<need)far_fade_rehash(tr,need);
    if (++tr->far_fade_gen == 0) tr->far_fade_gen = 1;
    if (tr->far_fade_dead > tr->far_fade_cap / 4) far_fade_rehash(tr, tr->far_fade_cap);
}

/* 查首次出现时间；新实例从当前时刻开始淡入 */
static float far_fade_birth(TerrainRenderer *tr, unsigned long long key, double now_ms) {
    if (!tr->far_fade || tr->far_fade_cap <= 0) return (float)(now_ms * 0.001);
    uint32_t mask = (uint32_t)tr->far_fade_cap - 1u;
    uint32_t i = (uint32_t)key & mask;
    uint32_t first_dead = 0xFFFFFFFFu;
    for (int probes=0;probes<tr->far_fade_cap;probes++) {
        PropFadeEnt *e = &tr->far_fade[i];
        if (e->key == key) {
            e->gen = tr->far_fade_gen;
            return (float)(e->t0 * 0.001);
        }
        if (e->key == 0) break;
        if (e->key == 1ull && first_dead == 0xFFFFFFFFu) first_dead = i;
        i = (i + 1u) & mask;
    }
    if(first_dead!=0xFFFFFFFFu) {
        i=first_dead;tr->far_fade_dead--;
    } else if(tr->far_fade[i].key) {
        if(tr->far_fade_cap<=INT_MAX/2&&far_fade_rehash(tr,tr->far_fade_cap*2))
            return far_fade_birth(tr,key,now_ms);
        return (float)(now_ms*.001);
    }
    tr->far_fade[i]=(PropFadeEnt){key,now_ms,tr->far_fade_gen};
    return (float)(now_ms*.001);
}

static void far_fade_prune(TerrainRenderer *tr) {
    if (!tr->far_fade) return;
    for (int i = 0; i < tr->far_fade_cap; i++) {
        PropFadeEnt *e = &tr->far_fade[i];
        if (e->key > 1ull && e->gen != tr->far_fade_gen) { e->key = 1ull; tr->far_fade_dead++; }
    }
}

/* 填远景实例：包围盒比例还原，避免拉宽 */
static void far_fill(FarPropInst *out, const PropInstance *p,
                     float ox, float oz, const PropUvRect *uv, uint32_t hsh, float span) {
    out->x = ox + p->x;
    out->y = p->y;
    out->z = oz + p->z;
    out->w = uv->fw * span;
    out->h = uv->fh * span;
    out->u0 = uv->u0; out->v0 = uv->v0; out->u1 = uv->u1; out->v1 = uv->v1;
    out->rot = p->rot_y;
    out->shade = 0.92f + (float)(hsh & 0xFFu) / 255.0f * 0.16f;
    out->birth = 0.0f;
}

static int chunk_prop_band_zone(const RegionData *c, float h, float px, float pz,
                                float near_r2, float full_r2, float cross_start_r2,
                                float cross_r2, float wide_r2, float detail_r2) {
    float ax = fabsf(c->center_x - px), az = fabsf(c->center_z - pz);
    float mnx = fmaxf(0.0f, ax - h), mnz = fmaxf(0.0f, az - h);
    float mxx = ax + h, mxz = az + h;
    float dmin2 = mnx * mnx + mnz * mnz;
    float dmax2 = mxx * mxx + mxz * mxz;
    float r0 = fminf(detail_r2, fminf(near_r2, fminf(full_r2, fminf(cross_start_r2, cross_r2))));
    float r1 = fmaxf(detail_r2, fmaxf(near_r2, fmaxf(full_r2, cross_start_r2)));
    float r2 = fmaxf(cross_r2, r1);
    float r3 = fmaxf(wide_r2, r2);
    if (r0 > 0.0f && dmax2 <= r0) return 1;
    if (dmin2 > r1 && dmax2 <= cross_r2) return 2;
    if (dmin2 > r2 && dmax2 <= wide_r2) return 3;
    if (dmin2 > r3) return 4;
    return 0;
}

static void collect_props(TerrainRenderer *tr, const RegionData *reg, const GameSettings *s,
                          int vd, int detail, int contact_cutoff) {
    RegionStream *st = reg->stream;
    float px = reg->center_x + tr->x, pz = reg->center_z + tr->z;
    float near_r2 = QLCG_PROP_NEAR_M * QLCG_PROP_NEAR_M;
    float full_r2 = (float)(QLCG_PROP_FULL_CHUNKS * CHUNK_SIZE) * (float)(QLCG_PROP_FULL_CHUNKS * CHUNK_SIZE);
    float detail_m = (float)(detail * CHUNK_SIZE);
    float detail_r2 = detail_m * detail_m;
    float cross_r2 = (float)(QLCG_PROP_SPRITE_CHUNKS * CHUNK_SIZE) * (float)(QLCG_PROP_SPRITE_CHUNKS * CHUNK_SIZE);
    float cross_start_r2 = (float)(QLCG_PROP_CROSS_START_CHUNKS * CHUNK_SIZE) *
                           (float)(QLCG_PROP_CROSS_START_CHUNKS * CHUNK_SIZE);
    float wide_r2 = (24.0f * CHUNK_SIZE) * (24.0f * CHUNK_SIZE);
    bool simple=s->vegetation_form==VEG_FORM_SIMPLE;
    bool far_all = !simple && qlcg_dev_far_all();
    if (far_all) { full_r2 = 0.0f; cross_start_r2 = 0.0f; detail_r2 = 0.0f; }
    if(!tr->prop_cache)tr->prop_cache=calloc(1,sizeof(*tr->prop_cache));
    struct TerrainPropCache *cache=tr->prop_cache;if(!cache)return;
    RegionData merged={0};int nt=0,nr=0,nc=0,nb=0;
    qlcg_terrain_settlement_begin(tr);
    for(int i=0;i<st->count;i++) {
        int slot=st->active[i];RegionData *c=st->slots[slot].data;
        if(!tr->chunks[slot].terrain_ready||tr->chunks[slot].revision!=c->mesh_revision||!in_radius(st,c,st->radius))continue;
        if(!in_radius(st,c,vd)) {
            if(vd==0)nr+=c->rock_count-nearby_cave_rocks_start(st,c);
            continue;
        }
        PropChunkCache *pc=cache->chunks+slot;
        bool base_match=pc->serial==st->slots[slot].serial&&pc->revision==c->mesh_revision&&pc->rock_count==c->rock_count&&
                        pc->vd==vd&&pc->detail==detail&&pc->season==tr->plant_season&&
                        pc->far_all==far_all&&pc->simple==simple;
        bool dirty=!base_match;
        if(base_match&&(pc->x!=px||pc->z!=pz)&&(c->tree_count>0||c->rock_count>0)) {
            int zone=chunk_prop_band_zone(c,pc->extent,px,pz,near_r2,full_r2,cross_start_r2,cross_r2,wide_r2,detail_r2);
            int old_zone=zone?chunk_prop_band_zone(c,pc->extent,pc->x,pc->z,near_r2,full_r2,cross_start_r2,cross_r2,wide_r2,detail_r2):0;
            if(!zone||zone!=old_zone) dirty=true;
            else { pc->x=px; pc->z=pz; }
        }
        if(dirty) {
            if(!qlcg_prop_buffer_reserve((void**)&pc->plants,&pc->plant_cap,c->tree_count,sizeof(PropBands))||
               !qlcg_prop_buffer_reserve((void**)&pc->rocks,&pc->rock_cap,c->rock_count,sizeof(PropBands)))return;
            pc->nt=pc->nr=pc->nc=pc->nb=0;
            float extent=0.0f;
            for(int j=0;j<c->tree_count;j++) {
                const PropInstance *p=&c->trees[j];
                extent=fmaxf(extent,fmaxf(fabsf(p->x),fabsf(p->z)));
                PropBands b=plant_bands(tr,c,j,px,pz,detail_r2,cross_r2,wide_r2);pc->plants[j]=b;
                pc->nt+=b.near3d;pc->nc+=b.cross;pc->nb+=b.bill;
            }
            for(int j=0;j<c->rock_count;j++) {
                const PropInstance *p=&c->rocks[j];
                extent=fmaxf(extent,fmaxf(fabsf(p->x),fabsf(p->z)));
                PropBands b=rock_bands(tr,c,j,px,pz,full_r2,cross_start_r2,cross_r2,wide_r2,simple);pc->rocks[j]=b;
                pc->nr+=b.near3d;pc->nc+=b.cross;pc->nb+=b.bill;
            }
            pc->serial=st->slots[slot].serial;pc->revision=c->mesh_revision;pc->rock_count=c->rock_count;
            pc->x=px;pc->z=pz;pc->extent=extent;pc->vd=vd;pc->detail=detail;
            pc->season=tr->plant_season;pc->far_all=far_all;pc->simple=simple;
        }
        nt+=pc->nt;nr+=pc->nr;nc+=pc->nc;nb+=pc->nb;
    }
    if(!qlcg_prop_buffer_reserve((void**)&cache->trees,&cache->tree_cap,nt+1,sizeof(PropInstance))||
       !qlcg_prop_buffer_reserve((void**)&cache->rocks,&cache->rock_cap,nr+1,sizeof(PropInstance))||
       !qlcg_prop_buffer_reserve((void**)&cache->cross,&cache->cross_cap,nc+1,sizeof(FarPropInst))||
       !qlcg_prop_buffer_reserve((void**)&cache->bill,&cache->bill_cap,nb+1,sizeof(FarPropInst)))return;
    merged.trees=cache->trees;merged.rocks=cache->rocks;
    FarPropInst *cross=cache->cross,*bill=cache->bill;
    bool collect_contacts = contact_cutoff >= 0 &&
        qlcg_prop_buffer_reserve((void **)&cache->contacts,&cache->contact_cap,nt+nc+nb,sizeof(*cache->contacts));
    int contacts = 0;
    bool contacts_changed = false;
    int ci = 0, bi = 0;
    if (tr->fade_origin_ms <= 0.0) tr->fade_origin_ms = qlcg_time_ms();
    double now_ms = qlcg_time_ms() - tr->fade_origin_ms;
    far_fade_reset(tr, nc + nb);
    struct { bool init, ok; PropUvRect uv; float span; double radius; } rock_lut[64] = {0};
    /* 近景入 3D 列表，远景入贴图两批，旗帜不随植被裁 */
    for (int i = 0; i < st->count; i++) {
        RegionData *c = st->slots[st->active[i]].data;
        PropChunkCache *pc=cache->chunks+st->active[i];
        if(!tr->chunks[st->active[i]].terrain_ready||tr->chunks[st->active[i]].revision!=c->mesh_revision)continue;
        if (!in_radius(st,c,st->radius)) continue;
        float ox = (float)((double)c->center_x - tr->anchor_x);
        float oz = (float)((double)c->center_z - tr->anchor_z);
        int lv = 0;
        bool lv_ok = false;
        if (in_radius(st,c,vd)) {
            bool contact_chunk = collect_contacts && (contact_cutoff < 3 || !in_radius(st,c,contact_cutoff-2));
            for (int j = 0; j < c->tree_count; j++) {
                PropBands b=pc->plants[j];
                const PropInstance *p = &c->trees[j];
                if (contact_chunk && !p->hanging && (b.near3d || b.cross || b.bill)) {
                    PlantContact disc = {ox+p->x, oz+p->z, qlcg_clampf(p->scale_x*.35f,.15f,5.0f)};
                    PlantContact *out = &cache->contacts[contacts];
                    if (contacts >= cache->contact_count || memcmp(out,&disc,sizeof(disc))) {
                        *out = disc;
                        contacts_changed = true;
                    }
                    contacts++;
                }
                if (b.near3d) {
                    if (!lv_ok) { lv = chunk_wind_level(tr,c,st->world); lv_ok = true; }
                    PropInstance v = *p; v.x += ox; v.z += oz; v.wind_level = (uint8_t)lv;
                    merged.trees[merged.tree_count++] = v;
                }
                if (!b.cross && !b.bill) continue;
                PropUvRect uv;
                if (!qlcg_prop_sprites_plant_form_uv(&tr->sprites, p->species, p->visual_season, p->hanging, &uv))
                    continue;
                uint32_t hsh = qlcg_hash_u32((uint32_t)c->center_cx * 73856093u ^
                                             (uint32_t)c->center_cz * 19349663u ^
                                             (uint32_t)j * 2654435761u);
                float birth = far_fade_birth(tr, far_fade_key(c->center_cx, c->center_cz, j, 0), now_ms);
                float span = 1.05f * fmaxf(p->scale_x, p->scale_y);
                PropInstance sprite=*p;
                if(p->hanging) {
                    const LpGeometry *g=qlcg_plant_geometry(p->species,qlcg_plant_placed_form(VEG_FORM_NORMAL,1),p->visual_season);
                    if(g) sprite.y+=(float)g->min_y*qlcg_plant_instance_scale(p->scale_y,g->height);
                }
                if (b.cross) {
                    far_fill(&cross[ci], &sprite, ox, oz, &uv, hsh, span);
                    cross[ci++].birth = birth;
                }
                if (b.bill) {
                    far_fill(&bill[bi], &sprite, ox, oz, &uv, hsh, span);
                    bill[bi].rot = 0.0f;
                    bill[bi].birth = birth;
                    bi++;
                }
            }
            for (int j = 0; j < c->rock_count; j++) {
                PropBands b=pc->rocks[j];
                const PropInstance *p = &c->rocks[j];
                if (b.near3d) {
                    PropInstance v = *p; v.x += ox; v.z += oz;
                    merged.rocks[merged.rock_count++] = v;
                }
                if (!b.cross && !b.bill) continue;
                int arch = p->archetype;
                PropUvRect uv;
                float span;
                double radius;
                if (arch >= 0 && arch < 64) {
                    if (!rock_lut[arch].init) {
                        rock_lut[arch].init = true;
                        rock_lut[arch].ok = qlcg_prop_sprites_rock_uv(&tr->sprites, arch, tr->plant_season, &rock_lut[arch].uv);
                        if (rock_lut[arch].ok) {
                            const RockGeometry *g = qlcg_rock_geometry(arch, ROCK_FORM_OUTCROP, tr->plant_season, 1);
                            rock_lut[arch].span = qlcg_rock_sprite_span(g);
                            rock_lut[arch].radius = g ? g->radius : 1.0;
                        }
                    }
                    if (!rock_lut[arch].ok) continue;
                    uv = rock_lut[arch].uv;
                    span = rock_lut[arch].span;
                    radius = rock_lut[arch].radius;
                } else {
                    if (!qlcg_prop_sprites_rock_uv(&tr->sprites, arch, tr->plant_season, &uv))
                        continue;
                    const RockGeometry *g = qlcg_rock_geometry(arch, ROCK_FORM_OUTCROP, tr->plant_season, 1);
                    span = qlcg_rock_sprite_span(g);
                    radius = g ? g->radius : 1.0;
                }
                uint32_t hsh = qlcg_hash_u32((uint32_t)c->center_cx * 19349663u ^
                                             (uint32_t)c->center_cz * 73856093u ^
                                             ((uint32_t)j + 7u) * 2654435761u);
                FarPropInst fi;
                float scale = qlcg_rock_instance_scale(p->scale_x, radius);
                far_fill(&fi, p, ox, oz, &uv, hsh, span * scale);
                fi.birth = far_fade_birth(tr, far_fade_key(c->center_cx, c->center_cz, j, 1), now_ms);
                if (b.cross) cross[ci++] = fi;
                if (b.bill) { fi.rot = 0.0f; bill[bi++] = fi; }
            }
        }
        else if(vd==0) {
            for(int j=nearby_cave_rocks_start(st,c);j<c->rock_count;j++) {
                PropInstance v=c->rocks[j];v.x+=ox;v.z+=oz;
                merged.rocks[merged.rock_count++]=v;
            }
        }
        if(c->flag_count>0 || qlcg_lot_scene_at(st->world,c->center_cx,c->center_cz) || qlcg_chd_workbench_count(st->world,c->center_cx,c->center_cz))
            qlcg_terrain_settlement_add(tr,reg,st->world,st->active[i]);
        if (c->flag_count > 0 && !lv_ok) { lv = chunk_wind_level(tr,c,st->world); lv_ok = true; }
        for (int j = 0; j < c->flag_count && merged.flag_count < 32; j++) {
            PropInstance v = c->flags[j]; v.x += ox; v.z += oz; v.wind_level = (uint8_t)lv;
            merged.flags[merged.flag_count++] = v;
        }
    }
    qlcg_prop_batches_upload(tr, &merged, s,
                 (float)((double)reg->center_x + tr->x - tr->anchor_x),
                 (float)((double)reg->center_z + tr->z - tr->anchor_z));
    far_fade_prune(tr);
    upload_far_props(tr, cross, ci, bill, bi);
    if (contacts_changed || contacts != cache->contact_count) tr->props_contact_revision++;
    cache->contact_count = contacts;
    if(tr->props_detail_distance!=detail||tr->props_distance!=vd)tr->probe_cache.valid=false;
    tr->props_revision = st->revision;
    tr->props_distance = vd;
    tr->props_form = s->vegetation_form;
    tr->props_detail_distance = detail;
    tr->props_contact_cutoff = contact_cutoff;
}

bool qlcg_terrain_plant_rendered(const TerrainRenderer *tr,const RegionData *reg,const RegionData *c,int index) {
    if (!tr->prop_cache || !reg->stream || tr->bound_stream!=reg->stream || tr->bound_stream_identity!=reg->stream->identity) return false;
    const RegionStream *st=reg->stream;
    int slot=qlcg_stream_slot(c->center_cx,c->center_cz);
    const PropChunkCache *p=&tr->prop_cache->chunks[slot];
    return p->plants && p->serial==st->slots[slot].serial && p->revision==c->mesh_revision &&
        in_radius(st,c,tr->props_distance) && p->plants[index].near3d;
}

void qlcg_terrain_props_refresh(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s,bool surface_updated) {
    RegionStream *st=reg->stream;int vd=qlcg_clampi(s->vegetation_distance,0,st->radius);
    int detail=qlcg_clampi(s->plant_detail_distance,0,MAX_RENDER_DISTANCE);
    int shadow=qlcg_clampi(s->shadow_distance,0,s->render_distance);
    int contact_cutoff=s->enhanced_lighting&&!s->scroll_style&&shadow<=vd+1?shadow:-1;
    uint32_t stamp=(uint32_t)(tr->weather_unix_ms/60000.0)*8u+(uint32_t)(tr->weather_sys.forced_id+1);
    bool settings_match=tr->props_distance==vd&&tr->props_form==s->vegetation_form&&tr->props_weather_stamp==stamp;
    settings_match=settings_match&&tr->props_detail_distance==detail&&tr->props_contact_cutoff==contact_cutoff;
    settings_match=settings_match && tr->props_caravan_revision==st->world->caravan_revision &&
        !qlcg_terrain_settlement_needs_refresh(tr,reg,st->world);
    if(settings_match&&tr->props_revision==st->revision&&tr->props_mesh_version==tr->mesh_version&&
       fabsf(tr->props_x-tr->x)<1&&fabsf(tr->props_z-tr->z)<1)return;
    double now=qlcg_time_ms();
    if(!surface_updated) {
        if(tr->preparing&&now>=tr->prepare_deadline)return;
        if(settings_match&&now-tr->props_ms<QLCG_PROP_REBUILD_MS)return;
    }
    double buffers=qlcg_metrics.buffer_ms;
    collect_props(tr,reg,s,vd,detail,contact_cutoff);
    tr->props_cpu_ms+=fmax(0,qlcg_time_ms()-now-(qlcg_metrics.buffer_ms-buffers));
    tr->props_x=tr->x;tr->props_z=tr->z;tr->props_ms=now;
    tr->props_weather_stamp=stamp;tr->props_mesh_version=tr->mesh_version;
    tr->props_caravan_revision=st->world->caravan_revision;
}
