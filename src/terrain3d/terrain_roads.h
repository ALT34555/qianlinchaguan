#ifndef QLCG_TERRAIN_ROADS_H
#define QLCG_TERRAIN_ROADS_H
#include "terrain_view.h"
#include "terrain_visibility.h"
#include "systems/world/road/world_road.h"
void qlcg_terrain_road_upload(TerrainRenderer *tr,TerrainChunkGPU *gpu,const RegionData *reg,const MacroWorld *w);
void qlcg_terrain_wagons_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const TerrainFrustum *frustum);
void qlcg_terrain_wagons_free(TerrainRenderer *tr);
void qlcg_terrain_roads_draw(TerrainRenderer *tr,const RegionData *reg,const TerrainFrustum *frustum);
#endif
