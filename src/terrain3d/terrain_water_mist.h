#ifndef QLCG_TERRAIN_WATER_MIST_H
#define QLCG_TERRAIN_WATER_MIST_H

#include "terrain_visual.h"
#include "terrain_visibility.h"

typedef enum {
    WATER_MIST_DROP, WATER_MIST_STREAM, WATER_MIST_CURTAIN
} TerrainMistSource;

typedef struct {
    TerrainWaterImpact impact;
    float distance,seed;
    TerrainMistSource source;
} TerrainMistEmitter;

typedef struct {
    TerrainMistEmitter items[16];
    int count;
} TerrainMistBatch;

void qlcg_water_mist_collect(TerrainMistBatch *batch,const TerrainFrustum *frustum,const float camera[3],
    TerrainWaterImpact impact,float ox,float oz,uint32_t seed,TerrainMistSource source);
void qlcg_water_mist_draw(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float relative_mvp[16],
    TerrainMistBatch *batch);

#endif
