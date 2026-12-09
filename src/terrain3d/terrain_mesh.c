#include "core/dev_tools.h"
#include "terrain_view.h"
#include "terrain_tools.h"
#include "terrain_farms.h"
#include "terrain_roads.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_water.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/model/buildings/building_model.h"
#include "systems/world/settlement/world_farm_surface.h"
#include "terrain_types.h"
#include "paint_surface.h"
#include "terrain_visibility.h"
#include "terrain_metrics.h"
#include "terrain_cliffs.h"
#include "terrain_caves.h"
#include "terrain_props.h"
#include "terrain_water_mesh.h"
#include "core/math_util.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stddef.h>

static void mesh_job_free(TerrainRenderer *tr);

static void release_rock_surface(GLuint *vao, GLuint *vbo) {
    if (*vao) qlcg_gl_delete_vertex_arrays(1, vao);
    if (*vbo) qlcg_gl_delete_buffers(1, vbo);
    *vao = *vbo = 0;
}

static void upload_rock_surface(GLuint *vao, GLuint *vbo, const TerrainVert *vertices, int count) {
    if (!count) {
        release_rock_surface(vao, vbo);
        return;
    }
    if (!*vao) glGenVertexArrays(1, vao);
    if (!*vbo) glGenBuffers(1, vbo);
    glBindVertexArray(*vao);
    glBindBuffer(GL_ARRAY_BUFFER, *vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)count * sizeof(*vertices), vertices, GL_STATIC_DRAW);
    qlcg_terrain_vertex_layout(0);
}

static void release_mesh(TerrainChunkGPU *c) {
    release_rock_surface(&c->road_vao,&c->road_instances);
    release_rock_surface(&c->cliff_vao, &c->cliff_vbo);
    release_rock_surface(&c->cave_vao, &c->cave_vbo);
    release_rock_surface(&c->falls.vao,&c->falls.vbo);
    release_rock_surface(&c->cave_water_vao,&c->cave_water_vbo);
    if (c->cutout_ebo) qlcg_gl_delete_buffers(1, &c->cutout_ebo);
    if (c->water_vao) qlcg_gl_delete_vertex_arrays(1, &c->water_vao);
    if (c->water_vbo) qlcg_gl_delete_buffers(1, &c->water_vbo);
    if (c->water_ebo) qlcg_gl_delete_buffers(1, &c->water_ebo);
    if (c->ice_ebo) qlcg_gl_delete_buffers(1, &c->ice_ebo);
    memset(c, 0, sizeof(*c));
}

void qlcg_terrain_clear_chunks(TerrainRenderer *tr) {
    tr->rain_roof.valid=false;
    qlcg_terrain_tools_cancel(tr);
    tr->probe_cache.valid=false;
    free(tr->paint_surface_cache);tr->paint_surface_cache=NULL;
    qlcg_terrain_props_reset(tr);
    mesh_job_free(tr);
    tr->mesh_version++;
    qlcg_terrain_cliffs_reset();
    if (tr->chunks) for (int i = 0; i < QLCG_STREAM_CAP; i++) release_mesh(&tr->chunks[i]);
    tr->terrain_next_slot = tr->terrain_free_count = 0;
    tr->bound_stream = NULL;
    tr->bound_stream_identity = 0;
    qlcg_weather_bind_world(&tr->weather_sys, NULL);
    tr->synced_unloads=0;
}

/* 扩容时在显卡内复制旧顶点 */
static void reserve_terrain(TerrainRenderer *tr, const RegionStream *st) {
    int min_side = 2 * (st->radius + 1) + 1;
    if (tr->terrain_capacity >= min_side * min_side && tr->terrain_capacity >= st->count) return;
    int side = qlcg_clampi(min_side + 2, 1, QLCG_STREAM_SIDE);
    int capacity = side * side;
    if (capacity < st->count) capacity = st->count;
    const GLsizeiptr stride = (CHUNK_CELLS + 1) * (CHUNK_CELLS + 1) * sizeof(TerrainVert);
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);
    if (!buffer) return;
    glBindBuffer(GL_COPY_WRITE_BUFFER, buffer);
    glBufferData(GL_COPY_WRITE_BUFFER, capacity * stride, NULL, GL_DYNAMIC_DRAW);
    GLint allocated = 0;
    glGetBufferParameteriv(GL_COPY_WRITE_BUFFER, GL_BUFFER_SIZE, &allocated);
    if (allocated != capacity * stride) {
        qlcg_gl_delete_buffers(1, &buffer);
        return;
    }
    if (tr->terrain_next_slot) {
        glBindBuffer(GL_ARRAY_BUFFER, tr->terrain_vbo);
        glCopyBufferSubData(GL_ARRAY_BUFFER, GL_COPY_WRITE_BUFFER, 0, 0, tr->terrain_next_slot * stride);
    }
    glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
    glBindVertexArray(tr->terrain_vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    qlcg_terrain_vertex_layout(0);
    qlcg_gl_delete_buffers(1, &tr->terrain_vbo);
    tr->terrain_vbo = buffer;
    tr->terrain_capacity = capacity;
}

enum { TERRAIN_SLAB_MAX = 64 };
typedef struct {
    float x, z, c, s, half_x, half_z, base, dx, dz;
} TerrainSlabPad;

struct TerrainMeshJob {
    TerrainChunkGPU pending;
    TerrainVert tv[(CHUNK_CELLS+1)*(CHUNK_CELLS+1)];
    TerrainCliffMesh cliffs;
    TerrainCaveMesh caves;
    uint32_t cutout[CHUNK_CELLS * CHUNK_CELLS * 6];
    int cutout_count;
    bool has_cutout;
    TerrainCliffSite sites[4];
    ChunkWaterMesh water;
    TerrainSlabPad slabs[TERRAIN_SLAB_MAX];
    int slab_count;
    uint32_t lot_sig, territory_rev;
    int slot,row;
    enum { MESH_SURFACE, MESH_ROCK, MESH_CAVE, MESH_WATER, MESH_UPLOAD } phase;
    int material_cursor;
    uint8_t materials[9];
    QlcgFarmSurface farm;
    bool roads;
    uint64_t serial;
    uint32_t revision,ice_revision;
    double ox,oz,anchor_x,anchor_z;
};
static uint32_t chunk_slab_signature(const MacroWorld *world, int cx, int cz) {
    uint32_t h = QLCG_FNV1A_OFFSET;
    if (!world || !world->opt.artificial_enabled) return h;
    const QlcgLot *lot = qlcg_lot_scene_at(world, cx, cz);
    const TerritoryFaction *f = qlcg_settlement_chunk(world, cx, cz);
    if (lot) {
        h = qlcg_fnv1a_u32(h, (uint32_t)lot->type);
        h = qlcg_fnv1a_u32(h, lot->revision);
        h = qlcg_fnv1a_u32(h, lot->work_revision);
        h = qlcg_fnv1a_u32(h, (uint32_t)lot->count);
        h = qlcg_fnv1a_u32(h, lot->seed);
    }
    return qlcg_fnv1a_u32(h, f ? 1u : 0u);
}
static void collect_chunk_slabs(const MacroWorld *world, const RegionData *reg, struct TerrainMeshJob *job) {
    job->slab_count = 0;
    job->lot_sig = chunk_slab_signature(world, reg->center_cx, reg->center_cz);
    job->territory_rev = world ? world->territory_revision : 0;
    if (!world || !world->opt.artificial_enabled) return;
    const QlcgLot *lot = qlcg_lot_scene_at(world, reg->center_cx, reg->center_cz);
    const TerritoryFaction *f = qlcg_settlement_chunk(world, reg->center_cx, reg->center_cz);
    if (!lot && !f) return;
    qlcg_lot_models_init();
    QlcgSettlementPart generated[QLCG_SETTLEMENT_PARTS];
    const QlcgSettlementPart *parts = lot ? lot->parts : generated;
    int count = lot ? lot->count : qlcg_settlement_layout(f, generated);
    for (int i = 0; i < count && job->slab_count < TERRAIN_SLAB_MAX; i++) {
        if (parts[i].parent >= 0 || parts[i].work_left > 0) continue;
        QlcgSettlementPart p;
        if (!qlcg_lot_scene_part(parts, i, &p)) continue;
        const QlcgBuildingModel *m = qlcg_lot_model(p.model);
        if (!m || (m->kind != QLCG_BUILDING_ROOM && m->kind != QLCG_BUILDING_YARD) ||
            m->grounding || m->plot_size[0] < 2.0f || m->plot_size[2] < 2.0f || m->bounds_min[1] > 0.05f) continue;
        float base, dx, dz;
        if (!qlcg_settlement_part_base(reg, parts + i, &base, &dx, &dz) || !isfinite(base)) continue;
        job->slabs[job->slab_count++] = (TerrainSlabPad){
            .x = p.x, .z = p.z, .c = cosf(p.yaw), .s = sinf(p.yaw),
            .half_x = m->plot_size[0] * .5f * p.scale + .05f,
            .half_z = m->plot_size[2] * .5f * p.scale + .05f,
            .base = base + p.y, .dx = dx, .dz = dz
        };
    }
}
static void mesh_job_free(TerrainRenderer *tr) {
    if(tr->mesh_job){free(tr->mesh_job->cliffs.vertices);free(tr->mesh_job->caves.vertices);free(tr->mesh_job);tr->mesh_job=NULL;}
}
static void build_surface_row(TerrainRenderer *tr, const RegionData *reg, struct TerrainMeshJob *job) {
    TerrainChunkGPU *gpu = &job->pending;
    TerrainVert *tv = job->tv;
    int z = job->row;
    for (int x = 0; x <= CHUNK_CELLS; x++) {
        int src = (z+1) * reg->width + x+1, dst = z*(CHUNK_CELLS+1)+x;
        float dx = (reg->heights[src+1] - reg->heights[src-1]) / (2*reg->step);
        float dz = (reg->heights[src+reg->width] - reg->heights[src-reg->width]) / (2*reg->step);
        if (reg->heights[src]>=reg->water_levels[src]-.02f ||
            (reg->water_kind && reg->water_kind[src]==WATER_KIND_FALL))
            qlcg_terrain_cliff_site(job->sites,x,z,dx,dz);
        if(dx*dx+dz*dz>1.0f) gpu->cliff_detail=true;
        if(x<16 && z<16 && reg->water_kind && reg->water_kind[src]==WATER_KIND_RIVER &&
           reg->water_levels[src]>reg->heights[src]+.05f) {
            int neighbors[4]={src-1,src+1,src-reg->width,src+reg->width};
            TerrainWaterImpact *emitter=&gpu->fall_emitters[(x>=8)+(z>=8)*2];
            for(int j=0;j<4;j++) {
                int upstream=neighbors[j];
                if(reg->water_kind[upstream]!=WATER_KIND_FALL || reg->heights[upstream]<=reg->heights[src]+1)continue;
                float drop=reg->water_levels[upstream]-reg->water_levels[src];
                if(drop<=1 || drop<=emitter->drop)continue;
                *emitter=(TerrainWaterImpact){
                    x*reg->step-16,reg->water_levels[src],z*reg->step-16,
                    j==0?1:j==1?-1:0,j==2?1:j==3?-1:0,
                    reg->step*.65f,drop,1
                };
            }
        }
        float lx = x*reg->step - CHUNK_SIZE*0.5f;
        float lz = z*reg->step - CHUNK_SIZE*0.5f;
        float h = reg->heights[src];
        float render_h = h;
        /* 仅下压块内顶面防院落穿模 */
        if (job->slab_count > 0 && x > 0 && x < CHUNK_CELLS && z > 0 && z < CHUNK_CELLS &&
            (reg->water_form == WATER_FORM_DRY || h >= reg->water_levels[src] - .02f)) {
            for (int si = 0; si < job->slab_count; si++) {
                const TerrainSlabPad *pad = job->slabs + si;
                float rx = lx - pad->x, rz = lz - pad->z;
                float ux = rx * pad->c + rz * pad->s, uz = -rx * pad->s + rz * pad->c;
                if (fabsf(ux) <= pad->half_x && fabsf(uz) <= pad->half_z) {
                    float plane = pad->base + rx * pad->dx + rz * pad->dz;
                    if (h <= plane + 1.2f) render_h = fminf(render_h, plane - .04f);
                }
            }
        }
        tv[dst] = (TerrainVert){(float)(job->ox+lx), render_h, (float)(job->oz+lz),
            reg->colors[src*3]/255.0f,reg->colors[src*3+1]/255.0f,reg->colors[src*3+2]/255.0f};
        int substrate=qlcg_chd_material(tr->bound_stream->world,reg->center_x+lx,reg->center_z+lz);
        qlcg_paint_surface_blend(tv+dst,reg,src,tr->plant_season,job->materials);
        if(substrate) {
            memset(tv[dst].paint,0,sizeof(tv[dst].paint));
            if(substrate==1 || substrate==5) tv[dst].paint[2]=255;
            else if(substrate==3) tv[dst].paint[3]=255;
            else if(substrate==4) tv[dst].paint[1]=255;
        }
        qlcg_farm_surface_sample(&job->farm,lx,lz,h,reg->water_form==WATER_FORM_DRY?-1e9f:reg->water_levels[src],tv[dst].farm);
        if(job->roads) {
            const MacroWorld *world=tr->bound_stream->world;
            RoadSurface s=qlcg_road_surface(world,reg->center_cx,reg->center_cz,reg->center_x+lx,reg->center_z+lz);
            float *road=tv[dst].road;road[2]=-8;
            if(s.edge>=0) {
                const RoadEdge *e=world->roads->edges+s.edge;
                bool dry=reg->water_form==WATER_FORM_DRY || h>=reg->water_levels[src]-.03f;
                road[0]=s.u;road[1]=s.v;road[2]=dry?s.clearance:-8;road[3]=(float)(1+4*e->tier+e->style);
            }
        } else tv[dst].road[2]=-8;
        if(substrate==6 && !tv[dst].farm[0]) {
            unsigned shade=(unsigned)(8+6*cosf(lx*3.14f));
            tv[dst].farm[0]=255;tv[dst].farm[1]=(uint8_t)(107-shade);
            tv[dst].farm[2]=(uint8_t)(78-shade);tv[dst].farm[3]=(uint8_t)(50-shade);
        }
    }
}

static void include_vertex(TerrainBounds *bounds, const TerrainVert *v) {
    bounds->min[0]=fminf(bounds->min[0],v->x);
    bounds->min[1]=fminf(bounds->min[1],v->y);
    bounds->min[2]=fminf(bounds->min[2],v->z);
    bounds->max[0]=fmaxf(bounds->max[0],v->x);
    bounds->max[1]=fmaxf(bounds->max[1],v->y);
    bounds->max[2]=fmaxf(bounds->max[2],v->z);
}

static void finish_rock_bounds(struct TerrainMeshJob *job, const RegionData *reg) {
    TerrainChunkGPU *gpu = &job->pending;
    qlcg_chunk_bounds(gpu,reg,job->ox,job->oz);
    if (job->slab_count) for (int i = 0; i < (CHUNK_CELLS+1)*(CHUNK_CELLS+1); i++)
        gpu->bounds.min[1] = fminf(gpu->bounds.min[1], job->tv[i].y);
    if (job->has_cutout || job->caves.count || job->cliffs.count) gpu->cliff_detail=true;
    for (int i=0;i<job->cliffs.count;i++) {
        job->cliffs.vertices[i].paint[2]=255;
        include_vertex(&gpu->bounds,&job->cliffs.vertices[i]);
    }
    for (int i=0;i<job->caves.count;i++) include_vertex(&gpu->bounds,&job->caves.vertices[i]);
}

static void upload_chunk_geometry(TerrainRenderer *tr, const RegionData *reg, struct TerrainMeshJob *job) {
    TerrainChunkGPU *gpu = &job->pending;
    gpu->cliff_vertex_count = job->cliffs.count;
    gpu->cave_vertex_count = job->caves.count;
    upload_rock_surface(&gpu->cliff_vao,&gpu->cliff_vbo,job->cliffs.vertices,job->cliffs.count);
    upload_rock_surface(&gpu->cave_vao,&gpu->cave_vbo,job->caves.vertices,job->caves.count);
    if (job->caves.count) tr->cave_uploads++;
    gpu->has_cutout=job->has_cutout;
    gpu->cutout_idx_count=job->cutout_count;
    if (job->has_cutout && job->cutout_count>0) {
        if (!gpu->cutout_ebo) glGenBuffers(1,&gpu->cutout_ebo);
        glBindVertexArray(0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu->cutout_ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,(GLsizeiptr)job->cutout_count*sizeof(uint32_t),job->cutout,GL_STATIC_DRAW);
    } else if (gpu->cutout_ebo) {
        qlcg_gl_delete_buffers(1,&gpu->cutout_ebo);
        gpu->cutout_ebo=0;
    }

    glBindBuffer(GL_ARRAY_BUFFER, tr->terrain_vbo);
    glBufferSubData(GL_ARRAY_BUFFER,
                    (GLintptr)((size_t)gpu->terrain_slot * sizeof(job->tv)),
                    (GLsizeiptr)sizeof(job->tv), job->tv);
    gpu->road_surface=job->roads;
    qlcg_terrain_road_upload(tr,gpu,reg,tr->bound_stream->world);
    gpu->terrain_ready = true;
    qlcg_water_mesh_upload(gpu,&job->water);
    gpu->ice_rev = reg->ice_revision;
    gpu->revision = reg->mesh_revision;
    gpu->lot_sig = job->lot_sig;
    gpu->territory_rev = job->territory_rev;
    gpu->paint_dirty = false;
}

static bool mesh_job_step(TerrainRenderer *tr, const RegionData *reg) {
    struct TerrainMeshJob *job = tr->mesh_job;
    if(job->material_cursor==0) {
        qlcg_farm_surface_at(&job->farm,tr->bound_stream->world,reg->center_cx,reg->center_cz);
        job->roads=qlcg_road_chunk_used(tr->bound_stream->world,reg->center_cx,reg->center_cz);
        collect_chunk_slabs(tr->bound_stream->world,reg,job);
    }
    if(job->material_cursor<9) {
        int i=job->material_cursor++;
        job->materials[i]=(uint8_t)qlcg_paint_surface_material(tr->paint_surface_cache,tr->bound_stream->world,
            reg->center_cx+i%3-1,reg->center_cz+i/3-1);
        return false;
    }
    switch (job->phase) {
    case MESH_SURFACE:
        build_surface_row(tr,reg,job);
        if (++job->row > CHUNK_CELLS) job->phase=MESH_ROCK;
        return false;
    case MESH_ROCK:
        qlcg_terrain_cliffs_build(&job->cliffs,reg,tr->bound_stream->world,job->sites,job->ox,job->oz);
        job->phase=MESH_CAVE;
        return false;
    case MESH_CAVE:
        if (!job->pending.cave_deferred && !qlcg_terrain_caves_step(&job->caves,job->cutout,
            &job->cutout_count,&job->has_cutout,reg,tr->bound_stream->world,job->tv,job->ox,job->oz)) return false;
        finish_rock_bounds(job,reg);
        job->phase=MESH_WATER;
        return false;
    case MESH_WATER:
        qlcg_water_mesh_build(reg,&job->water);
        job->pending.river_revision=qlcg_cave_water_chunk_revision(reg);
        job->phase=MESH_UPLOAD;
        return false;
    case MESH_UPLOAD:
        upload_chunk_geometry(tr,reg,job);
        return true;
    }
    return false;
}

static bool upload_chunk(TerrainRenderer *tr, int slot, bool defer_cave) {
    if (tr->mesh_job && tr->mesh_job->slot != slot) return false;
    TerrainChunkGPU *gpu = &tr->chunks[slot];
    const RegionChunkSlot *chunk = &tr->bound_stream->slots[slot];
    const RegionData *reg = chunk->data;
    double start = qlcg_time_ms(), buffers = qlcg_metrics.buffer_ms;
    if (!tr->mesh_job) {
        struct TerrainMeshJob *job = calloc(1, sizeof(*job));
        if (!job) return false;
        job->pending = *gpu;
        job->pending.cave_deferred = defer_cave;
        job->pending.cliff_detail = false;
        memset(job->pending.fall_emitters, 0, sizeof(job->pending.fall_emitters));
        job->slot = slot;
        job->serial = chunk->serial;
        job->revision = reg->mesh_revision;
        job->ice_revision = reg->ice_revision;
        job->ox = (double)reg->center_x - tr->anchor_x;
        job->oz = (double)reg->center_z - tr->anchor_z;
        job->anchor_x = tr->anchor_x;
        job->anchor_z = tr->anchor_z;
        tr->mesh_job = job;
    }
    bool ready;
    do {
        ready = mesh_job_step(tr, reg);
    } while (!ready && (!tr->preparing || qlcg_time_ms() < tr->prepare_deadline));
    if (ready) {
        tr->mesh_job->pending.falls=gpu->falls;
        *gpu = tr->mesh_job->pending;
        tr->mesh_version++;
        mesh_job_free(tr);
    }
    tr->mesh_cpu_ms += fmax(0, qlcg_time_ms() - start - (qlcg_metrics.buffer_ms - buffers));
    return ready;
}

static bool defer_caves(const TerrainRenderer *tr,const RegionData *view,const RegionData *chunk,bool underground) {
    return chunk->caves && !qlcg_terrain_cave_visible(chunk,view->center_x-chunk->center_x+tr->x,
        tr->y,view->center_z-chunk->center_z+tr->z,underground);
}

/* 近处已显示的地形和植被同帧更新 */
static bool upload_near_surface_updates(TerrainRenderer *tr, const RegionData *view,bool underground) {
    const RegionStream *st = view->stream;
    bool updated = false, preparing = tr->preparing;
    tr->preparing = false;
    for (int i = 0; i < st->offset_count && st->offsets[i].distance2 <= 2; i++) {
        RegionStreamOffset offset = st->offsets[i];
        int slot = qlcg_stream_slot(st->center_cx + offset.x, st->center_cz + offset.z);
        const TerrainChunkGPU *gpu = &tr->chunks[slot];
        const RegionData *data = st->slots[slot].data;
        if (!data || !gpu->terrain_ready || gpu->revision == data->mesh_revision) continue;
        if (tr->mesh_job && tr->mesh_job->slot != slot) mesh_job_free(tr);
        if (upload_chunk(tr, slot, defer_caves(tr,view,st->slots[slot].data,underground))) updated = true;
    }
    tr->preparing = preparing;
    return updated;
}

void qlcg_terrain_upload_region(TerrainRenderer *tr, const RegionData *reg, const GameSettings *s) {
    if (!reg || !reg->stream) return;
    if (!qlcg_terrain_ensure_gpu(tr) || !tr->chunks) return;
    bool use_sprites=s->vegetation_form!=VEG_FORM_SIMPLE;
    if (use_sprites!=tr->sprite_atlas_requested) {
        if (use_sprites) qlcg_prop_sprites_init(&tr->sprites,qlcg_dev_sprite_dir("content/assets/sprites"));
        else qlcg_prop_sprites_free(&tr->sprites);
        tr->sprite_atlas_requested=use_sprites;
    }
    double t0 = qlcg_time_ms();
    bool preparing=tr->preparing;
    RegionStream *st = reg->stream;
    if (tr->bound_stream != st || tr->bound_stream_identity != st->identity) {
        qlcg_terrain_clear_chunks(tr);
        tr->bound_stream = st;
        tr->bound_stream_identity = st->identity;
    }
    if(qlcg_paint_surface_sync(&tr->paint_surface_cache,st->world)) {
        for(int i=0;i<st->count;i++) {
            int slot=st->active[i];
            if(!qlcg_paint_mesh_dirty(tr->paint_surface_cache,slot))continue;
            if(tr->mesh_job&&tr->mesh_job->slot==slot)mesh_job_free(tr);
            tr->chunks[slot].paint_dirty=true;
        }
    }
    if (st->world) {
        qlcg_weather_set_seed(&tr->weather_sys, st->world->opt.seed);
        qlcg_weather_bind_world(&tr->weather_sys, st->world);
    }
    reserve_terrain(tr, st);
    if (tr->synced_unloads!=st->unloaded_total) for (int i=0;i<QLCG_STREAM_CAP;i++) {
        TerrainChunkGPU *g=&tr->chunks[i];
        RegionChunkSlot *c = &st->slots[i];
        if (g->serial && (!c->data || g->serial != c->serial)) {
            tr->terrain_free_slots[tr->terrain_free_count++] = (uint16_t)g->terrain_slot;
            release_mesh(g);
        }
    }
    tr->synced_unloads=st->unloaded_total;
    /* 跨宏观格时重设锚点 */
    double cell = 1.0;
    if (st->world && st->world->columns > 0 && st->world->circumference > 1.0f)
        cell = (double)st->world->circumference / (double)st->world->columns;
    if (cell < 32.0) cell = 32.0;
    int acx = (int)floor(reg->center_x / cell);
    int acz = (int)floor(reg->center_z / cell);
    if (acx != tr->anchor_cell_x || acz != tr->anchor_cell_z || tr->anchor_x == 0.0) {
        tr->preparing=false;mesh_job_free(tr);
        tr->anchor_cell_x = acx;
        tr->anchor_cell_z = acz;
        tr->anchor_x = ((double)acx + 0.5) * cell;
        tr->anchor_z = ((double)acz + 0.5) * cell;
        for (int i = 0; i < QLCG_STREAM_CAP; i++) tr->chunks[i].terrain_ready = false;
    }
    if(tr->mesh_job) {
        struct TerrainMeshJob *j=tr->mesh_job;RegionChunkSlot *slot=&st->slots[j->slot];
        if(!slot->data||slot->serial!=j->serial||slot->data->mesh_revision!=j->revision||
           slot->data->ice_revision!=j->ice_revision||tr->anchor_x!=j->anchor_x||tr->anchor_z!=j->anchor_z)mesh_job_free(tr);
    }
    const RegionData *eye_chunk=qlcg_region_chunk_at(reg,tr->x,tr->z,NULL,NULL);
    bool underground=eye_chunk && eye_chunk->caves && qlcg_cave_is_inside(reg,tr->x,tr->y,tr->z);
    bool surface_updated = upload_near_surface_updates(tr,reg,underground);
    if(tr->preparing)qlcg_terrain_props_refresh(tr,reg,s,surface_updated);
    int ice_uploads = 0;
    for (int i = 0; i < st->count; i++) {
        int slot = st->active[i];
        RegionChunkSlot *c = &st->slots[slot];
        TerrainChunkGPU *g = &tr->chunks[slot];
        const RegionData *d = c->data;
        bool center=d->center_cx==st->center_cx&&d->center_cz==st->center_cz;
        if(tr->preparing&&qlcg_time_ms()>=tr->prepare_deadline&&
           !center)continue;
        if (!g->serial) {
            if (tr->terrain_free_count) {
                g->terrain_slot = tr->terrain_free_slots[--tr->terrain_free_count];
            } else {
                if (tr->terrain_next_slot >= tr->terrain_capacity) continue;
                g->terrain_slot = tr->terrain_next_slot++;
            }
            g->serial=c->serial;
        }
        bool defer_cave = defer_caves(tr,reg,d,underground);
        g->cave_visible=!defer_cave;
        if (st->world && g->terrain_ready && g->territory_rev != st->world->territory_revision) {
            uint32_t sig = chunk_slab_signature(st->world, d->center_cx, d->center_cz);
            g->territory_rev = st->world->territory_revision;
            if (sig != g->lot_sig) {
                if (tr->mesh_job && tr->mesh_job->slot == slot) mesh_job_free(tr);
                g->paint_dirty = true;
            }
        }
        if (g->paint_dirty || g->revision != d->mesh_revision || !g->terrain_ready ||
            (g->cave_deferred && !defer_cave)) {
            bool background=tr->preparing;
            if(center) {
                tr->preparing=false;
                if(tr->mesh_job&&tr->mesh_job->slot!=slot)mesh_job_free(tr);
            }
            upload_chunk(tr, slot, defer_cave);
            tr->preparing=background;
        } else if (g->ice_rev != d->ice_revision && ice_uploads < 6) {
            /* 投影之外的独立冰更新：不触发地形与植被重传 */
            qlcg_water_mesh_refresh_ice(g, d);
            ice_uploads++;
        }
    }
    qlcg_terrain_farms_prepare(tr,reg,st->world,s->vegetation_form);
    if(!tr->preparing)qlcg_terrain_props_refresh(tr,reg,s,surface_updated);
    tr->upload_ms = qlcg_time_ms()-t0;
    tr->preparing=preparing;
}

void qlcg_terrain_stream_update(TerrainRenderer *tr, RegionData *reg, const GameSettings *s) {
    if (!reg || !reg->stream) return;
    double aspect=tr->viewport_h>0?(double)tr->viewport_w/tr->viewport_h:1.77;
    qlcg_region_stream_view(reg->stream,tr->yaw,(float)atan(tan(s->fov*QLCG_PI/360)*aspect));
    double ts=qlcg_time_ms();
    qlcg_region_stream_update(reg,tr->x,tr->z,tr->plant_season,s,tr->preparing?fmax(0,(tr->prepare_deadline-ts)*.5):1.5);
    tr->stream_ms+=qlcg_time_ms()-ts;
    RegionStream *st = reg->stream;
    float nx = (st->center_cx+0.5f)*CHUNK_SIZE;
    float nz = (st->center_cz+0.5f)*CHUNK_SIZE;
    float dx = nx-reg->center_x, dz = nz-reg->center_z;
    if (!tr->build_camera && (dx!=0 || dz!=0)) {
        tr->x -= dx; tr->z -= dz;
        tr->hover_lx -= dx; tr->hover_lz -= dz;
        for (int i = 0; i < tr->river_pt_count; i++) {
            tr->river_pts_x[i] -= dx; tr->river_pts_z[i] -= dz;
        }
        reg->center_x = nx; reg->center_z = nz;
        reg->center_cx = st->center_cx; reg->center_cz = st->center_cz;
        st->revision++;
    }
    qlcg_terrain_upload_region(tr,reg,s);
}

void qlcg_terrain_prepare_frame(TerrainRenderer *tr,RegionData *reg,const GameSettings *s) {
    tr->stream_ms=tr->props_cpu_ms=tr->mesh_cpu_ms=tr->upload_cpu_ms=0;
    double start=qlcg_time_ms();tr->prepare_deadline=start+1.5;tr->preparing=true;
    qlcg_terrain_stream_update(tr,reg,s);tr->preparing=false;
    tr->upload_cpu_ms=qlcg_metrics.buffer_ms;
    tr->budget_overrun_ms=fmax(0,qlcg_time_ms()-tr->prepare_deadline);
}
void qlcg_terrain_require_ground(RegionData *reg,float x,float z) {
    if(!reg||!reg->stream)return;
    qlcg_region_stream_require(reg,x,z);
}
