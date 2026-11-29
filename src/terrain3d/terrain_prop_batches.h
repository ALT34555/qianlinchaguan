#ifndef QLCG_TERRAIN_PROP_BATCHES_H
#define QLCG_TERRAIN_PROP_BATCHES_H

#include "terrain_view.h"

typedef struct { bool near3d, cross, bill; } PropBands;
typedef struct { float x, z, radius; } PlantContact;
typedef struct {
    uint64_t serial;
    uint32_t revision;
    PropBands *plants,*rocks;
    int plant_cap,rock_cap,rock_count,nt,nr,nc,nb;
    float x,z,extent;
    int vd,detail,season;
    bool far_all, simple;
} PropChunkCache;
struct TerrainPropCache {
    PropChunkCache chunks[QLCG_STREAM_CAP];
    PropInstance *trees,*rocks;
    PlantBatch *plant_batches[QLCG_MAX_PLANT_BATCH],*rock_batches[QLCG_MAX_ROCK_BATCH];
    int counts[QLCG_MAX_PLANT_BATCH],offsets[QLCG_MAX_PLANT_BATCH],active_keys[QLCG_MAX_PLANT_BATCH];
    int *keys,key_cap,instance_cap;
    PlantInstGPU *instances;
    FarPropInst *cross,*bill;
    int tree_cap,rock_cap,cross_cap,bill_cap;
    PlantContact *contacts;
    int contact_cap, contact_count;
};
bool qlcg_prop_buffer_reserve(void **data, int *capacity, int count, size_t stride);
void qlcg_prop_batches_upload(TerrainRenderer *tr, const RegionData *reg,
                              const GameSettings *settings, float px, float pz);

#endif
