#ifndef QLCG_TERRAIN_SURFACE_DRAW_H
#define QLCG_TERRAIN_SURFACE_DRAW_H

#include "terrain_view.h"

typedef struct { int shared, cutout; } TerrainDrawBatch;
void qlcg_terrain_queue_surface(TerrainRenderer *tr, TerrainDrawBatch *batch, int slot, bool far_lod);
void qlcg_terrain_draw_surfaces(TerrainRenderer *tr, const TerrainDrawBatch *batch, bool depth_only);

#endif
