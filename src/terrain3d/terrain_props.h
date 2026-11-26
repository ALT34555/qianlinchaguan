#ifndef QLCG_TERRAIN_PROPS_H
#define QLCG_TERRAIN_PROPS_H

#include "terrain_view.h"

void qlcg_terrain_props_reset(TerrainRenderer *tr);
void qlcg_terrain_props_refresh(TerrainRenderer *tr, const RegionData *reg,
                                const GameSettings *settings, bool surface_updated);

#endif
