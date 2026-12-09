#include "terrain_prop_batches.h"
#include "terrain_types.h"
#include "terrain_visibility.h"
#include "core/math_util.h"
#include <string.h>
#include "core/dev_tools.h"
#include "systems/model/plants/plant_material.h"
#include "systems/model/plants/shui/shore_plants.h"
#include "systems/model/rocks/rock_material.h"
#include <math.h>
#include <stdlib.h>

bool qlcg_prop_buffer_reserve(void **data,int *capacity,int count,size_t stride) {
    if(count<=*capacity)return true;
    int n=count+count/2+32;void *next=realloc(*data,(size_t)n*stride);
    if(!next)return false;*data=next;*capacity=n;return true;
}

static bool reserve_instances(struct TerrainPropCache *cache, int count) {
    return count > 0 &&
        qlcg_prop_buffer_reserve((void **)&cache->keys,&cache->key_cap,count,sizeof(*cache->keys)) &&
        qlcg_prop_buffer_reserve((void **)&cache->instances,&cache->instance_cap,count,sizeof(*cache->instances));
}

static int upload_active_batches(struct TerrainPropCache *cache, PlantBatch **batches, int used) {
    int total = 0;
    for (int i=0;i<used;i++) {
        int key=cache->active_keys[i], count=cache->counts[key];
        if (count) qlcg_plant_batch_instances(batches[key],cache->instances+cache->offsets[key]-count,count);
        total+=count;
        cache->counts[key]=0;
    }
    return total;
}

/* 超出细节距离的模型回退简模 */
static int plant_form_at(const PropInstance *p, int setting, float px, float pz,
                         float detail_r2, float near_r2) {
    float dx = p->x - px, dz = p->z - pz;
    float d2 = dx * dx + dz * dz;
    if (d2 > (qlcg_plant_uses_sprite(p->category) ? detail_r2 : near_r2))
        return qlcg_plant_placed_form(VEG_FORM_SIMPLE,p->hanging);
    if (p->category == PLANT_CAT_SHUI && d2 > 96.0f*96.0f &&
        qlcg_shore_plant_index(qlcg_plant_species_id(p->species)) >= 0)
        return qlcg_plant_placed_form(VEG_FORM_SIMPLE,p->hanging);
    return qlcg_plant_placed_form(qlcg_plant_model_form(setting, p->shape_variant),p->hanging);
}

static void upload_plants(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s,float px,float pz) {
    struct TerrainPropCache *cache=tr->prop_cache;
    float near_r=qlcg_dev_prop_radius(QLCG_PROP_NEAR_M);
    float detail=(float)(qlcg_clampi(s->plant_detail_distance,0,MAX_RENDER_DISTANCE)*CHUNK_SIZE);
    for (int i=0;i<tr->plant_batch_count;i++) {
        PlantBatch *b=tr->plants+i;
        b->inst_count=0;
        cache->plant_batches[qlcg_plant_batch_key(b->species,b->season,b->form)]=b;
    }
    tr->plant_inst_total=0;tr->probe_plant_radius=0;
    if (!reserve_instances(cache,reg->tree_count)) return;

    int used=0;
    for (int i=0;i<reg->tree_count;i++) {
        const PropInstance *p=reg->trees+i;
        int key=-1;
        if (p->species<255 && p->visual_season<PD_SEASON_COUNT) {
            int form=plant_form_at(p,s->vegetation_form,px,pz,detail*detail,near_r*near_r);
            key=qlcg_plant_batch_key(p->species,p->visual_season,form);
            if (!cache->counts[key]++) cache->active_keys[used++]=key;
        }
        cache->keys[i]=key;
    }
    int next=0;
    for (int i=0;i<used;i++) {
        int key=cache->active_keys[i],form=key%QLCG_PLANT_FORM_SLOTS;
        int variant=key/QLCG_PLANT_FORM_SLOTS;
        PlantBatch *b=cache->plant_batches[key];
        bool fresh=!b;
        if (fresh && tr->plant_batch_count<QLCG_MAX_PLANT_BATCH) b=tr->plants+tr->plant_batch_count;
        if (!b || !qlcg_plant_batch_setup(b,variant/PD_SEASON_COUNT,form,variant%PD_SEASON_COUNT)) {
            cache->counts[key]=0;
            continue;
        }
        if (fresh) tr->plant_batch_count++;
        cache->plant_batches[key]=b;
        cache->offsets[key]=next;
        next+=cache->counts[key];
    }
    for (int i=0;i<reg->tree_count;i++) {
        int key=cache->keys[i];
        if (key<0 || !cache->counts[key]) continue;
        const PropInstance *p=reg->trees+i;
        const PlantBatch *b=cache->plant_batches[key];
        float scale=qlcg_plant_instance_scale(p->scale_y,b->height);
        tr->probe_plant_radius=fmaxf(tr->probe_plant_radius,b->radius*scale);
        cache->instances[cache->offsets[key]++]=(PlantInstGPU){p->x,p->y,p->z,p->rot_y,scale,
            p->model_state==PLANT_STATE_WITHERED || p->model_state==PLANT_STATE_PLANTED_WITHERED?
            -1.0f:(float)p->wind_level};
    }
    tr->plant_inst_total = upload_active_batches(cache,cache->plant_batches,used);
}

const PlantBatch *qlcg_terrain_plant_batch(const TerrainRenderer *tr,int key) {
    const PlantBatch *b=tr->prop_cache?tr->prop_cache->plant_batches[key]:NULL;
    return b && b->inst_count>0?b:NULL;
}

enum { ORE_BATCH_BASE=QLCG_MAX_ROCK_BATCH-ROCK_ORE_COUNT-ROCK_SPELEOTHEM_COUNT,
       SPELEOTHEM_BATCH_BASE=ORE_BATCH_BASE+ROCK_ORE_COUNT };

static int rock_batch_key(int archetype, int form, int season) {
    int speleothem=qlcg_speleothem_index(archetype);
    if (speleothem>=0) return SPELEOTHEM_BATCH_BASE+speleothem;
    int ore=qlcg_ore_rock_index(archetype);
    if (ore>=0) return ORE_BATCH_BASE+archetype-ROCK_ORE_ARCH_BASE;
    int coral = qlcg_coral_index(archetype);
    if (coral < 0) return archetype;
    return ROCK_CATALOG_CAPACITY + (coral*SHORE_FORM_COUNT+form)*CORAL_PALETTE_COUNT+season;
}

static int rock_prop_key(const PropInstance *p, int rock_count, int setting, float px, float pz) {
    if (p->archetype < rock_count || qlcg_ore_rock_index(p->archetype)>=0 || qlcg_speleothem_index(p->archetype)>=0)
        return rock_batch_key(p->archetype,0,0);
    if (qlcg_coral_index(p->archetype) < 0 || p->visual_season >= CORAL_PALETTE_COUNT) return -1;
    float dx = p->x-px, dz = p->z-pz;
    int form = setting == VEG_FORM_SIMPLE || dx*dx+dz*dz > 96.0f*96.0f
        ? SHORE_SIMPLE : qlcg_shore_model_form(qlcg_plant_model_form(setting, p->shape_variant));
    return rock_batch_key(p->archetype, form, p->visual_season);
}

static void upload_rocks(TerrainRenderer *tr,const RegionData *reg,int setting,float px,float pz) {
    struct TerrainPropCache *cache=tr->prop_cache;
    for (int i=0;i<tr->rock_batch_count;i++) {
        PlantBatch *b=tr->rocks+i;
        b->inst_count=0;
        cache->rock_batches[rock_batch_key(b->species,b->form,b->season)]=b;
    }
    tr->rock_inst_total=0;
    if (!reserve_instances(cache,reg->rock_count)) return;

    int used=0,rock_count=qlcg_rock_material_init();
    for (int i=0;i<reg->rock_count;i++) {
        int key=rock_prop_key(reg->rocks+i,rock_count,setting,px,pz);
        cache->keys[i]=key;
        if (key>=0 && !cache->counts[key]++) cache->active_keys[used++]=key;
    }
    int next=0;
    for (int i=0;i<used;i++) {
        int key=cache->active_keys[i];
        int index=key,form=ROCK_FORM_OUTCROP,season=tr->plant_season;
        if (key>=SPELEOTHEM_BATCH_BASE) {
            index=ROCK_SPELEOTHEM_BASE+key-SPELEOTHEM_BATCH_BASE;
            season=0;
        } else if (key>=ORE_BATCH_BASE) {
            index=ROCK_ORE_ARCH_BASE+key-ORE_BATCH_BASE;
            season=0;
        } else if (key>=ROCK_CATALOG_CAPACITY) {
            int coral=key-ROCK_CATALOG_CAPACITY;
            index=CORAL_ARCH_BASE+coral/(SHORE_FORM_COUNT*CORAL_PALETTE_COUNT);
            form=coral/CORAL_PALETTE_COUNT%SHORE_FORM_COUNT;
            season=coral%CORAL_PALETTE_COUNT;
        }
        PlantBatch *b=cache->rock_batches[key];
        bool fresh=!b;
        if (fresh && tr->rock_batch_count<QLCG_MAX_ROCK_BATCH) b=tr->rocks+tr->rock_batch_count;
        if (!b || !qlcg_rock_batch_setup(b,index,form,season,1)) {
            cache->counts[key]=0;
            continue;
        }
        if (fresh) tr->rock_batch_count++;
        cache->rock_batches[key]=b;
        cache->offsets[key]=next;
        next+=cache->counts[key];
    }
    for (int i=0;i<reg->rock_count;i++) {
        int key=cache->keys[i];
        if (key<0 || !cache->counts[key]) continue;
        const PropInstance *p=reg->rocks+i;
        const PlantBatch *b=cache->rock_batches[key];
        float scale=qlcg_coral_index(p->archetype)>=0 ? qlcg_plant_instance_scale(p->scale_y,b->height) :
            qlcg_outcrop_instance_scale(p->archetype,p->scale_x,b->radius);
        float level=(p->cave_gravel || key>=SPELEOTHEM_BATCH_BASE)?-2.0f-p->cave_sky/255.0f:0;
        cache->instances[cache->offsets[key]++]=(PlantInstGPU){p->x,p->y,p->z,p->rot_y,scale,level};
    }
    tr->rock_inst_total = upload_active_batches(cache,cache->rock_batches,used);
}

static int upload_prop_fallback(GLuint vbo, const PropInstance *props, int count, float scale) {
    if (count <= 0) return 0;
    size_t bytes = (size_t)count * sizeof(PropInstGPU);
    PropInstGPU *instances = malloc(bytes);
    if (!instances) return 0;
    for (int i = 0; i < count; i++) {
        const PropInstance *p = &props[i];
        instances[i] = (PropInstGPU){p->x, p->y, p->z, p->scale_x * scale, p->scale_y * scale,
                                    p->scale_z * scale, p->rot_y, p->r, p->g, p->b};
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)bytes, instances, GL_DYNAMIC_DRAW);
    free(instances);
    return count;
}

void qlcg_prop_batches_upload(TerrainRenderer *tr, const RegionData *reg, const GameSettings *s,
                         float px, float pz) {
    upload_plants(tr, reg, s, px, pz);
    float scale = s->vegetation_form == VEG_FORM_SIMPLE ? 0.85f : 1.0f;
    tr->tree_inst_count = tr->plant_inst_total ? 0
        : upload_prop_fallback(tr->tree_inst_vbo, reg->trees, reg->tree_count, scale);
    upload_rocks(tr, reg, s->vegetation_form, px, pz);
    tr->rock_inst_count = tr->rock_inst_total ? 0
        : upload_prop_fallback(tr->rock_inst_vbo, reg->rocks, reg->rock_count, 1.0f);

    FlagInstGPU fi[sizeof(reg->flags) / sizeof(reg->flags[0])];
    for (int i = 0; i < reg->flag_count; i++) {
        const PropInstance *p = &reg->flags[i];
        uint32_t tc = p->trim_color;
        fi[i] = (FlagInstGPU){p->x, p->y, p->z, 1.0f, 0.0f,
                              p->r, p->g, p->b,
                              (float)((tc >> 16) & 0xFF) / 255.0f,
                              (float)((tc >> 8) & 0xFF) / 255.0f,
                              (float)(tc & 0xFF) / 255.0f,
                              (float)p->wind_level};
    }
    glBindBuffer(GL_ARRAY_BUFFER, tr->flag_inst_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(reg->flag_count * (int)sizeof(FlagInstGPU)), fi, GL_DYNAMIC_DRAW);
    tr->flag_inst_count = reg->flag_count;
}

void qlcg_batch_vao(const PlantBatch *b,GLuint vao,GLuint instance) {
    const GLint sizes[5]={3,1,3,1,1};
    const size_t offsets[5]={offsetof(PlantVertex,px),offsetof(PlantVertex,baked_shade),
        offsetof(PlantVertex,cr),offsetof(PlantVertex,part),offsetof(PlantVertex,h)};
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,b->vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,b->ebo);
    for(int i=0;i<5;i++) {
        glEnableVertexAttribArray(i);glVertexAttribDivisor(i,0);
        glVertexAttribPointer(i,sizes[i],GL_FLOAT,GL_FALSE,sizeof(PlantVertex),(void*)offsets[i]);
    }
    const size_t inst_offsets[4]={0,offsetof(PlantInstGPU,rot),offsetof(PlantInstGPU,scale),offsetof(PlantInstGPU,level)};
    glBindBuffer(GL_ARRAY_BUFFER,instance);
    for(int i=0;i<4;i++) {
        glEnableVertexAttribArray(5+i);glVertexAttribDivisor(5+i,1);
        glVertexAttribPointer(5+i,i?1:3,GL_FLOAT,GL_FALSE,sizeof(PlantInstGPU),(void*)inst_offsets[i]);
    }
}
typedef struct {
    const float *positions, *normals;
    const uint8_t *colors, *wind_parts;
    const uint32_t *indices;
    int vertex_count, index_count;
    float radius, height;
} BatchGeometry;

static void release_model_batch(PlantBatch *b) {
    if (b->vao) {
        qlcg_gl_delete_vertex_arrays(1,&b->vao);
        GLuint buffers[]={b->vbo,b->ebo,b->inst_vbo};
        qlcg_gl_delete_buffers(3,buffers);
    }
    qlcg_batch_cpu_free(b);
    memset(b,0,sizeof(*b));
}

static bool upload_model_batch(PlantBatch *b, const BatchGeometry *g, int capacity) {
    if (g->vertex_count<=0 || g->index_count<=0) return false;
    PlantVertex *vertices=malloc((size_t)g->vertex_count*sizeof(*vertices));
    if (!vertices) return false;
    if (b->vao) release_model_batch(b);
    b->height=g->height;
    b->radius=g->radius;
    b->low_y=INFINITY;
    b->high_y=-INFINITY;
    float max_height=fmaxf(g->height,.01f);
    for (int i=0;i<g->vertex_count;i++) {
        const float *p=g->positions+3*i, *n=g->normals+3*i;
        const uint8_t *rgb=g->colors+3*i;
        vertices[i]=(PlantVertex){p[0],p[1],p[2],(float)qlcg_lp_shade_of(n[0],n[1],n[2]),
            rgb[0]/255.f,rgb[1]/255.f,rgb[2]/255.f,
            g->wind_parts?(float)g->wind_parts[i]:0,g->wind_parts?qlcg_clampf(p[1]/max_height,0,1):0};
        b->radius=fmaxf(b->radius,hypotf(p[0],p[2]));
        b->low_y=fminf(b->low_y,p[1]);
        b->high_y=fmaxf(b->high_y,p[1]);
    }
    b->wind_pad=g->wind_parts ? .15f*hypotf(b->radius,b->high_y) : 0;
    glGenVertexArrays(1,&b->vao);
    glGenBuffers(1,&b->vbo);
    glGenBuffers(1,&b->ebo);
    glGenBuffers(1,&b->inst_vbo);
    glBindVertexArray(b->vao);
    glBindBuffer(GL_ARRAY_BUFFER,b->vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)g->vertex_count*sizeof(*vertices),vertices,GL_STATIC_DRAW);
    free(vertices);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,b->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,(GLsizeiptr)g->index_count*sizeof(*g->indices),g->indices,GL_STATIC_DRAW);
    qlcg_batch_vao(b,b->vao,b->inst_vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)capacity*sizeof(PlantInstGPU),NULL,GL_DYNAMIC_DRAW);
    glBindVertexArray(0);
    b->idx_count=g->index_count;
    b->inst_cap=capacity;
    b->inst_count=0;
    return true;
}

bool qlcg_plant_batch_setup(PlantBatch *b,int species,int form,int season) {
    if (b->vao && b->species==species && b->form==form && b->season==season) return true;
    const LpGeometry *g=qlcg_plant_geometry(species,form,season);
    if (!g) return false;
    BatchGeometry source={g->positions,g->normals,g->colors,g->wind_parts,g->indices,
        g->vertex_count,g->index_count,(float)g->radius,(float)g->height};
    if (!upload_model_batch(b,&source,2048)) return false;
    b->species=species;b->form=form;b->season=season;
    b->category=qlcg_plant_species_category(species);
    return true;
}

bool qlcg_rock_batch_setup(PlantBatch *b,int index,int form,int season,int chunk) {
    if (b->vao && b->species==index && b->form==form && b->season==season) return true;
    const RockGeometry *g=qlcg_rock_geometry(index,form,season,chunk);
    if (!g) return false;
    BatchGeometry source={g->positions,g->normals,g->colors,NULL,g->indices,
        g->vertex_count,g->index_count,(float)g->radius,(float)g->height};
    if (!upload_model_batch(b,&source,1024)) return false;
    b->species=index;b->form=form;b->season=season;
    return true;
}

void qlcg_plant_batches_clear(TerrainRenderer *tr) {
    for (int i=0;i<tr->plant_batch_count;i++) release_model_batch(&tr->plants[i]);
    tr->plant_batch_count=0;
    tr->plant_inst_total=0;
}

void qlcg_rock_batches_clear(TerrainRenderer *tr) {
    for (int i=0;i<tr->rock_batch_count;i++) release_model_batch(&tr->rocks[i]);
    tr->rock_batch_count=0;
    tr->rock_inst_total=0;
}

/* 实例缓冲按需扩容 */
void qlcg_plant_batch_instances(PlantBatch *b, const PlantInstGPU *inst, int count) {
    if (!b->vao) return;
    if(count<=0){b->inst_count=0;return;}
    if(b->all_instances&&b->cached_count==count&&!memcmp(b->all_instances,inst,(size_t)count*sizeof(*inst))){b->inst_count=count;return;}
    if(count>b->cpu_capacity) {
        int capacity=count+count/2+32;
        void *all=malloc((size_t)capacity*sizeof(*inst)),*visible=malloc((size_t)capacity*sizeof(*inst));
        if(!all||!visible){free(all);free(visible);return;}
        qlcg_batch_cpu_free(b);b->all_instances=all;b->visible_instances=visible;b->cpu_capacity=capacity;
    }
    memcpy(b->all_instances,inst,(size_t)count*sizeof(*inst));b->inst_count=count;b->cached_count=count;b->content_version++;
}
