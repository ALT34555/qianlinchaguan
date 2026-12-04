#ifndef QLCG_TERRAIN_SETTLEMENT_H
#define QLCG_TERRAIN_SETTLEMENT_H
#include "terrain_view.h"
#include "terrain_visibility.h"
#include "terrain_visual.h"
#include "systems/world/model/buildings/building_appearance.h"
typedef struct {
    int cx,cz,part;
    uint32_t revision;
    const QlcgBuildingAppearance *appearance;
    bool roof;
} TerrainSettlementPreview;
uint32_t qlcg_terrain_settlement_revision(const TerrainRenderer *tr);
void qlcg_terrain_settlement_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const TerrainFrustum *frustum,GLuint program,bool shadows);
void qlcg_terrain_torch_mesh_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                 const TerrainVisualFrame *frame,const TerrainFrustum *frustum,GLuint program);
void qlcg_terrain_workbench_outline(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                   const TerrainToolHit *aim,GLuint *vao,GLsizei *vertices);
void qlcg_terrain_settlement_prepare_editor(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                                           const TerrainSettlementPreview *preview);
void qlcg_terrain_settlement_lights(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,float night);
void qlcg_terrain_settlement_glass(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                                  const TerrainVisualFrame *frame,const TerrainFrustum *frustum,
                                  const float forward[3],const float fog_color[3]);
void qlcg_terrain_settlement_fire(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
    const TerrainVisualFrame *frame,const TerrainFrustum *frustum,const float right[3],const float up[3]);
void qlcg_terrain_held_torch_fire(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float proj[16]);
void qlcg_terrain_settlement_begin(TerrainRenderer *tr);
void qlcg_terrain_settlement_add(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int slot);
bool qlcg_terrain_settlement_needs_refresh(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w);
void qlcg_terrain_settlement_free(TerrainRenderer *tr);
int qlcg_terrain_settlement_visible(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int *slots,const TerritoryFaction **factions,int capacity);
#endif
