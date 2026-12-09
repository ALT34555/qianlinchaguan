/* 舆图植被内部状态与接口 */
#ifndef QLCG_ATLAS_VEGETATION_INTERNAL_H
#define QLCG_ATLAS_VEGETATION_INTERNAL_H

#include "atlas_vegetation.h"
#include "terrain3d/prop_sprites.h"
#include "systems/world/surface/surface_stream.h"

#define GUILD_CACHE 4096
#define OVERVIEW_CACHE 4096
#define TREE_CACHE 256
#define VISIT_CAP 8192

typedef struct {
    float x,z;
    int species;
} SingleTree;
typedef struct {
    const MacroWorld *world;
    int x,z,species;
    uint32_t delta,surface;
    float wx,wz;
} GuildMarker;
typedef struct {
    const MacroWorld *world;
    int x,z,species;
    double step;
    uint32_t delta,surface;
} OverviewMarker;
typedef struct {
    const MacroWorld *world;
    int x,z,count;
    uint32_t delta,surface;
    uint64_t touched;
    SingleTree *trees;
} TreeMarkers;
typedef struct {
    const MacroWorld *world;
    int x,z;
    uint32_t generation;
} Visit;
struct AtlasVegetation {
    PropSprites sprites;
    GuildMarker guilds[GUILD_CACHE];
    OverviewMarker overview[OVERVIEW_CACHE];
    TreeMarkers chunks[TREE_CACHE];
    Visit visited[VISIT_CAP];
    uint32_t visit_generation;
    RegionBuildJob *job;
    const MacroWorld *job_world;
    int job_x,job_z;
    uint32_t job_delta,job_surface;
    uint64_t frame,job_frame;
    bool singles_visible;
};
typedef struct {
    float x,y,width,height;
    float alpha;
    double deadline,step;
    int stride,mode;
} VegetationView;

bool qlcg_atlas_vegetation_visit(struct AtlasVegetation *v,const MacroWorld *w,int x,int z);
void qlcg_atlas_vegetation_icon(struct AtlasVegetation *v,const AtlasRenderer *ar,const MacroWorld *view,
                                const MacroWorld *source,const CalendarSnapshot *date,UiContext *ui,
                                double wx,double wz,double ox,double oz,int species,bool guild,float alpha,
                                float x,float y,float width,float height);
void qlcg_atlas_vegetation_draw_grid_point(struct AtlasVegetation *v,const AtlasRenderer *ar,const MacroWorld *w,
                                           const MacroWorld *source,const CalendarSnapshot *date,UiContext *ui,
                                           VegetationView view,int gx,int gz,double ox,double oz);
void qlcg_atlas_vegetation_draw_grid(struct AtlasVegetation *v,const AtlasRenderer *ar,const MacroWorld *w,
                                     const CalendarSnapshot *date,UiContext *ui,int mode,float alpha,double deadline,
                                     float x,float y,float width,float height);

#endif
