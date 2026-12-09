#ifndef QLCG_TERRAIN_WATERFALL_MESH_H
#define QLCG_TERRAIN_WATERFALL_MESH_H

#include "terrain_view.h"
#include "systems/world/caves/world_caves.h"

typedef struct {
    float x,y,z,across,travel,side,strength,air,impact,pool,darkness;
} WaterfallVertex;

typedef struct {
    WaterfallVertex *vertices;
    int count,capacity;
    bool failed;
    TerrainWaterImpact stream_impacts[TERRAIN_STREAM_IMPACTS];
} WaterfallMesh;

enum { WATERFALL_LANES=8 };
typedef WaterfallVertex WaterfallRow[WATERFALL_LANES+1];

void qlcg_waterfall_strip(WaterfallMesh *mesh,const RegionData *c,
                          const WaterfallRow a,const WaterfallRow b,bool channel);
void qlcg_waterfall_cave_strip(WaterfallMesh *mesh,const RegionData *c,const WaterfallRow a,
                              const WaterfallRow b,const float *air_a,const float *air_b);
void qlcg_cave_waterfalls(WaterfallMesh *mesh,const RegionData *c,const QlcgCave *cave);
void qlcg_waterfall_stream(WaterfallMesh *mesh,const RegionData *c);
void qlcg_waterfall_stream_impact(WaterfallMesh *mesh,const RegionData *c,TerrainWaterImpact impact);
float qlcg_waterfall_curtain(WaterfallMesh *mesh,const RegionData *c,const QlcgCave *v,TerrainWaterImpact *impact);
int qlcg_waterfall_prepare(TerrainChunkGPU *gpu,const RegionData *c,bool cave);
#endif
