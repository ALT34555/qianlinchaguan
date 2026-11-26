#ifndef QLCG_TERRAIN_CAMERA_H
#define QLCG_TERRAIN_CAMERA_H

#include "terrain_view.h"

float qlcg_terrain_camera_travel(const RegionData *reg,const float origin[3],const float offset[3]);
void qlcg_terrain_camera_reticle(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                           const float fwd[3],const float right[3],const float up[3],
                           const float proj[16],float shake_x,float shake_y,const TerrainToolHit *aim);

#endif
