/* 农田渲染内部状态定义 */
#ifndef QLCG_TERRAIN_FARMS_INTERNAL_H
#define QLCG_TERRAIN_FARMS_INTERNAL_H

#include "terrain_farms.h"
#include "terrain_types.h"
#include "systems/world/settlement/world_farm_surface.h"

enum { FARM_VISIBLE_CAP=16,FARM_PLACEMENT_CAP=64,FARM_MODEL_CAP=32,FARM_CROP_CAP=576 };
typedef struct {
    int cx,cz,faction,plot_id;
    uint64_t serial,touched;
    uint32_t mesh;
    double anchor_x,anchor_z;
    const MacroWorld *world;
    float plot[5];
    PropInstGPU crops[QLCG_FARM_CROP_ROWS*QLCG_FARM_CROP_ROWS];
    int crop_count;
    bool crops_valid;
    WaterFormState water_form;
} FarmPlacement;
typedef struct {
    GLuint vao,vbo,ebo,instances;
    char id[80];
    int stage,season,form,index_count,count,last_count;
    uint32_t hash;
    PropInstGPU crops[FARM_CROP_CAP];
} FarmModel;
struct TerrainFarms {
    FarmPlacement placements[FARM_PLACEMENT_CAP];
    FarmPlacement *active[FARM_VISIBLE_CAP];
    uint64_t frame;
    FarmModel models[FARM_MODEL_CAP];
    int count;
    const MacroWorld *world;
    const RegionStream *stream;
    uint64_t stream_identity;
    FarmModel *submitted[FARM_VISIBLE_CAP];
    double anchor_x,anchor_z;
};

#endif
