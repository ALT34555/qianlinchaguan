#ifndef QLCG_TERRAIN_SETTLEMENT_H
#define QLCG_TERRAIN_SETTLEMENT_H
#include "terrain_view.h"
#include "terrain_visibility.h"
#include "terrain_visual.h"
void qlcg_terrain_torch_build_geometry(LpGeometry *geometry);
void qlcg_terrain_settlement_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,GLuint program);
void qlcg_terrain_torch_mesh_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                 const TerrainVisualFrame *frame,const TerrainFrustum *frustum,GLuint program);
void qlcg_terrain_workbench_outline(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                   const TerrainToolHit *aim,GLuint *vao,GLsizei *vertices);
void qlcg_terrain_settlement_prepare_editor(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world);
void qlcg_terrain_settlement_lights(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,float night);
void qlcg_terrain_settlement_fire(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
    const TerrainVisualFrame *frame,const TerrainFrustum *frustum,const float right[3],const float up[3]);
void qlcg_terrain_held_torch_fire(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float proj[16]);
void qlcg_terrain_settlement_begin(TerrainRenderer *tr);
void qlcg_terrain_settlement_add(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int slot);
bool qlcg_terrain_settlement_needs_refresh(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w);
void qlcg_terrain_settlement_free(TerrainRenderer *tr);
int qlcg_terrain_settlement_visible(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int *slots,const TerritoryFaction **factions,int capacity);
#endif
