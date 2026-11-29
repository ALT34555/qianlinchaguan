#ifndef QLCG_TERRAIN_RENDER_PASSES_H
#define QLCG_TERRAIN_RENDER_PASSES_H

#include "terrain_visual.h"
#include "terrain_visibility.h"
#include "terrain_outline.h"

GLuint qlcg_terrain_bind_settlement_program(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float fog_color[3]);
void qlcg_terrain_draw_props(TerrainRenderer *tr, const RegionData *reg, const MacroWorld *w,
                             const TerrainVisualFrame *frame, const TerrainFrustum *frustum,
                             const float relative_mvp[16], const float fog_color[3],
                             float ground_band, const TerrainToolHit *aim, TerrainOutlineMesh *outline);
void qlcg_terrain_draw_water(TerrainRenderer *tr, const RegionData *reg, const TerrainVisualFrame *frame,
                             const TerrainFrustum *frustum, const float relative_mvp[16],
                             const float sky_top[3], const float sky_bot[3], int pixel_height,
                             const TerrainEditArea *edit_area,float edit_opacity);
void qlcg_terrain_bind_edit_area(GLuint program,const TerrainRenderer *tr,const TerrainEditArea *area,float opacity);
void qlcg_terrain_draw_weather(TerrainRenderer *tr,const RegionData *reg,const TerrainVisualFrame *frame);
void qlcg_terrain_prepare_rain_roof(TerrainRenderer *tr,const RegionData *reg);

#endif
