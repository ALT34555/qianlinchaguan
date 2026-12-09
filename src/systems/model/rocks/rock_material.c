/* 岩石材料实现 */
#include "rock_material.h"
#include "rock_arch.h"
#include "rock_def.h"
#include "systems/model/rocks/ore/rock_ore_boulder.h"
#include "systems/model/shore/shore_models.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROCK_DATA_DIR "content/data/world/rocks"
#define ROCK_GEO_SLOTS 256

typedef struct {
    int          index;
    int          form;
    int          season;
    int          chunk;
    int          ready;
    RockGeometry geo;
    DecorationShape shape;
} RockGeoSlot;

static int          g_loaded = 0;
static int          g_count = 0;
static RockGeoSlot (*g_outcrop)[4] = NULL;
static RockGeoSlot *g_geo = NULL;
static RockGeoSlot *g_ore = NULL;
static RockGeoSlot *g_speleothems = NULL;
static int          g_geo_count = 0;

int qlcg_rock_material_init(void) {
    if (g_loaded) return g_count;
    int n = qlcg_rock_load(ROCK_DATA_DIR);
    if (n <= 0) {
        fprintf(stderr, "[rock] 岩石数据装载失败，沿用占位网格\n");
        g_loaded = 1;
        g_count = 0;
        return 0;
    }
    g_count = n;
    g_loaded = 1;
    return n;
}

void qlcg_rock_material_shutdown(void) {
    qlcg_coral_shutdown();
    if (g_outcrop) {
        for (int i = 0; i < g_count; i++) {
            for (int season = 0; season < 4; season++)
                qlcg_rock_geometry_free(&g_outcrop[i][season].geo);
        }
        free(g_outcrop);
        g_outcrop = NULL;
    }
    if (g_ore) {
        for (int i=0;i<ROCK_ORE_COUNT;i++) qlcg_rock_geometry_free(&g_ore[i].geo);
        free(g_ore);
        g_ore = NULL;
    }
    if (g_speleothems) {
        for (int i=0;i<ROCK_SPELEOTHEM_COUNT;i++) qlcg_rock_geometry_free(&g_speleothems[i].geo);
        free(g_speleothems);
        g_speleothems = NULL;
    }
    if (g_geo) {
        for (int i = 0; i < g_geo_count; i++) {
            if (g_geo[i].ready) qlcg_rock_geometry_free(&g_geo[i].geo);
        }
        free(g_geo);
        g_geo = NULL;
    }
    g_geo_count = 0;
    if (g_loaded) qlcg_rock_unload();
    g_loaded = 0;
    g_count = 0;
}

int qlcg_rock_material_count(void) { return g_count; }

static RockGeoSlot *geo_slot(int index, int form, int season, int chunk) {
    if (form == ROCK_FORM_OUTCROP && chunk == 1) {
        if (!g_outcrop) g_outcrop = calloc(ROCK_CATALOG_CAPACITY, sizeof(*g_outcrop));
        return g_outcrop ? &g_outcrop[index][season] : NULL;
    }
    if (!g_geo) g_geo = calloc(ROCK_GEO_SLOTS, sizeof(*g_geo));
    if (!g_geo) return NULL;
    for (int i = 0; i < g_geo_count; i++) {
        RockGeoSlot *s = &g_geo[i];
        if (s->index == index && s->form == form && s->season == season && s->chunk == chunk)
            return s;
    }
    if (g_geo_count >= ROCK_GEO_SLOTS) return NULL;

    RockGeoSlot *s = &g_geo[g_geo_count++];
    memset(s, 0, sizeof(*s));
    s->index = index;
    s->form = form;
    s->season = season;
    s->chunk = chunk;
    return s;
}

static void build_coal_piece(RockGeometry *geometry,int variant) {
    enum { SIDES=7,LEVELS=5 };
    static const double outline[2][SIDES][2]={
        {{.96,.02},{.55,.66},{-.18,.74},{-.78,.45},{-.88,-.26},{-.24,-.66},{.63,-.56}},
        {{.83,-.04},{.65,.44},{.08,.67},{-.64,.54},{-.94,-.18},{-.49,-.54},{.28,-.68}}
    };
    static const double fracture[2][SIDES]={
        {.25,.36,.42,.32,.24,.20,.19},
        {.37,.35,.26,.23,.19,.27,.36}
    };
    static const double roof[2][SIDES]={
        {.40,.53,.65,.57,.47,.53,.62},
        {.53,.66,.58,.42,.36,.50,.62}
    };
    static const double scale[LEVELS]={.74,.99,.94,.92,.81};
    double ring[LEVELS][SIDES][3];
    for(int i=0;i<SIDES;i++) {
        const double *edge=outline[variant][i];
        double h=fracture[variant][i];
        const double height[LEVELS]={-.055,.13,h,h+.029+.013*(i%3),roof[variant][i]};
        for(int j=0;j<LEVELS;j++) {
            ring[j][i][0]=scale[j]*edge[0]+(j>=3?.034:0);
            ring[j][i][1]=height[j];
            ring[j][i][2]=scale[j]*edge[1]-(j>=3?.033:0);
        }
    }
    LpRgb coal=qlcg_lp_rgb(42,41,47),dark=qlcg_lp_rgb(28,27,32);
    LpRgb seam=qlcg_lp_rgb(70,66,78),break_face=qlcg_lp_rgb(53,50,59);
    RockBuilder b;
    qlcg_rock_builder_init(&b,NULL);
    for(int level=0;level<LEVELS-1;level++) for(int i=0;i<SIDES;i++) {
        int next=(i+1)%SIDES;
        LpRgb side=level==2 && (i+variant)%4!=3?seam:(i%3==1?break_face:coal);
        qlcg_rock_quad(&b,ring[level][i],ring[level+1][i],ring[level+1][next],ring[level][next],
                       side,ROCK_MAT_SOLID);
    }
    for(int i=1;i<SIDES-1;i++) qlcg_rock_tri(&b,ring[0][0],ring[0][i],ring[0][i+1],dark,ROCK_MAT_SOLID);
    const double ridge[]={variant?.28:.23,.76,variant?.14:.25};
    const double shoulder[]={variant?-.36:-.31,variant?.61:.68,-.22};
    const double (*top)[3]=ring[LEVELS-1];
    for(int i=0;i<3;i++) qlcg_rock_tri(&b,ridge,top[i+1],top[i],i==1?break_face:coal,ROCK_MAT_SOLID);
    for(int i=3;i<SIDES;i++) qlcg_rock_tri(&b,shoulder,top[(i+1)%SIDES],top[i],i==5?break_face:coal,ROCK_MAT_SOLID);
    qlcg_rock_tri(&b,top[0],shoulder,ridge,coal,ROCK_MAT_SOLID);
    qlcg_rock_tri(&b,top[3],ridge,shoulder,break_face,ROCK_MAT_SOLID);
    qlcg_rock_build(&b,geometry);
    qlcg_rock_builder_free(&b);
}

static void build_ore_piece(RockGeometry *geometry,int kind,int variant) {
    if(kind==0) {
        build_coal_piece(geometry,variant);
        return;
    }
    static const unsigned char base[3][3]={{48,47,56},{79,56,42},{67,48,43}};
    static const unsigned char color[3][3]={{90,86,104},{62,155,117},{158,72,46}};
    LpRgb matrix=qlcg_lp_rgb(base[kind][0],base[kind][1],base[kind][2]);
    LpRgb mineral=qlcg_lp_rgb(color[kind][0],color[kind][1],color[kind][2]);
    LpRng rng;
    qlcg_lp_rng_seed(&rng,34987u+971u*(unsigned)kind+601u*(unsigned)variant);
    RockBuilder b;
    qlcg_rock_builder_init(&b,&rng);
    RockBlobOpts body={.center={0,.38,0},.radius={.92,.47,variant?.62:.79},
        .sides=6+kind,.rings=3,.color=matrix,.cap_color={NAN,NAN,NAN},.jitter=.19,.mat=ROCK_MAT_SOLID};
    qlcg_rock_blob(&b,&body);
    for(int i=0;i<2+variant;i++) {
        float x=-.40f+.40f*i,z=i==1?-.39f:.39f;
        RockBlobOpts nugget={.center={x,.62-.05*i,z},
            .radius={.36-.04*i,kind==1?.31:.25,kind==1?.27:.36},.sides=kind==1?4:5,
            .rings=2,.color=mineral,.cap_color={NAN,NAN,NAN},.jitter=.24,.mat=ROCK_MAT_SOLID};
        qlcg_rock_blob(&b,&nugget);
    }
    qlcg_rock_build(&b,geometry);
    qlcg_rock_builder_free(&b);
}

static RockGeoSlot *rock_model(int index, int form, int season, int chunk) {
    int speleothem=qlcg_speleothem_index(index);
    if(speleothem>=0) {
        if (!g_speleothems) g_speleothems = calloc(ROCK_SPELEOTHEM_COUNT, sizeof(*g_speleothems));
        if (!g_speleothems) return NULL;
        RockGeoSlot *s=g_speleothems+speleothem;
        if(!s->ready) {
            qlcg_speleothem_build(speleothem,&s->geo);
            qlcg_collision_bounds(&s->shape,s->geo.positions,s->geo.vertex_count);
            s->ready=s->geo.index_count>0?1:-1;
        }
        return s->ready>0?s:NULL;
    }
    int ore=qlcg_ore_rock_index(index);
    if (ore>=0) {
        if (!g_ore) g_ore = calloc(ROCK_ORE_COUNT, sizeof(*g_ore));
        if (!g_ore) return NULL;
        RockGeoSlot *s=g_ore+index-ROCK_ORE_ARCH_BASE;
        if (s->ready) return s->ready>0?s:NULL;
        if(index>=ROCK_ORE_CLUSTER_BASE) {
            if(index>=ROCK_ORE_BOULDER_BASE) qlcg_ore_boulder_build(index,&s->geo);
            else build_ore_piece(&s->geo,ore,(index-ROCK_ORE_CLUSTER_BASE)/ROCK_ORE_KINDS);
            s->ready=s->geo.index_count>0 && s->geo.triangle_count<=200?1:-1;
            if(s->ready<0) return NULL;
            qlcg_collision_bounds(&s->shape,s->geo.positions,s->geo.vertex_count);
            return s;
        }
        LpRng rng;
        qlcg_lp_rng_seed(&rng,51009u+871u*(unsigned)ore);
        RockBuilder b;
        qlcg_rock_builder_init(&b,&rng);
        const LpRgb base[]={qlcg_lp_rgb(40,40,46),qlcg_lp_rgb(82,61,45),qlcg_lp_rgb(80,54,48)};
        const LpRgb seams[]={qlcg_lp_rgb(96,92,105),qlcg_lp_rgb(49,140,110),qlcg_lp_rgb(166,68,42)};
        RockBlobOpts body={.center={0,.42,0},.radius={.9,.49,.76},.sides=6+ore,.rings=3,
            .color=base[ore],.cap_color={NAN,NAN,NAN},.jitter=.17,.mat=ROCK_MAT_SOLID};
        if (ore==0) { body.center[1]=.33;body.radius[1]=.40; }
        qlcg_rock_blob(&b,&body);
        if (ore==0) {
            for (int j=0;j<2;j++) {
                RockSlabOpts slab={.center={-.09+j*.14,.39+j*.16,0},.rx=.87-j*.12,.rz=.77-j*.14,
                    .thickness=.11,.sides=6,.tilt=.14,.bearing=.6,.color=seams[ore],.jitter=.16,.rot_y=.23*j};
                qlcg_rock_slab(&b,&slab);
            }
        } else {
            for (int j=0;j<3;j++) {
                RockBlobOpts nodule={.center={-.36+j*.33,.58+j*.04,j&1?-.4:.39},
                    .radius={.35,.29+j*.045,.33},.sides=5+ore,.rings=2,.color=seams[ore],
                    .cap_color={NAN,NAN,NAN},.jitter=.25,.mat=ROCK_MAT_SOLID};
                qlcg_rock_blob(&b,&nodule);
            }
        }
        qlcg_rock_build(&b,&s->geo);
        qlcg_rock_builder_free(&b);
        s->ready=s->geo.index_count>0?1:-1;
        if (s->ready<0) return NULL;
        qlcg_collision_bounds(&s->shape,s->geo.positions,s->geo.vertex_count);
        return s;
    }
    if (index < 0 || index >= g_count) return NULL;
    if (form < 0 || form >= ROCK_FORM_COUNT) form = ROCK_FORM_OUTCROP;
    if (season < 0 || season >= 4) season = 1;
    RockGeoSlot *s = geo_slot(index, form, season, chunk);
    if (!s || s->ready < 0) return NULL;
    if (s->ready) return s;
    s->ready = -1;

    const char *id = qlcg_rock_id(index);
    if (!id) return NULL;
    RockBuildDef d;
    if (!qlcg_rock_build_def(id, season, form, chunk, &d)) return NULL;
    int ok = qlcg_rock_arch_build(&d, &s->geo);
    qlcg_rock_free_def(&d);
    if (!ok) return NULL;
    qlcg_collision_bounds(&s->shape,s->geo.positions,s->geo.vertex_count);
    s->ready = 1;
    return s;
}

const RockGeometry *qlcg_rock_geometry(int index, int form, int season, int chunk) {
    int coral = qlcg_coral_index(index);
    if (coral >= 0) return qlcg_coral_geometry(coral, form, season);
    RockGeoSlot *s = rock_model(index, form, season, chunk);
    return s ? &s->geo : NULL;
}

const DecorationShape *qlcg_rock_collision_shape(int index, int form, int season, int chunk) {
    RockGeoSlot *s = rock_model(index, form, season, chunk);
    return s ? &s->shape : NULL;
}

float qlcg_rock_sprite_span(const RockGeometry *g) {
    return g ? fmaxf(0.2f, 1.05f * (float)fmax(g->height, 2.0 * g->radius)) : 1.05f;
}
