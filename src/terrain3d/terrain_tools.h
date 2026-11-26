#ifndef QLCG_TERRAIN_TOOLS_H
#define QLCG_TERRAIN_TOOLS_H

#include "terrain_view.h"

typedef struct {
    InventoryItem item;
    float cx, cy, size, radians;
} TerrainHandSprite;

typedef struct {
    bool pressed, held;
    float dt;
} TerrainToolInput;

unsigned qlcg_terrain_hand_sprites(const TerrainRenderer *tr,const MacroWorld *w,
                                   float fov,float width,float height,TerrainHandSprite out[2]);
float qlcg_terrain_hand_swing(const TerrainRenderer *tr,int hand,double now,InventoryItem *active);
typedef struct {
    float wrist[3],scale,cos_yaw,sin_yaw;
} TerrainFlagPose;
void qlcg_terrain_flags_draw(TerrainRenderer *tr,const float vp[16],const TerrainFlagPose *flags,
                             unsigned count,float daylight);
void qlcg_terrain_tools_world_draw(TerrainRenderer *tr,const MacroWorld *w,const float vp[16],
                                   const float wrists[2][3],float body_scale,float daylight);

/* 返回提示文案键 */
const char *qlcg_terrain_tool_use(TerrainRenderer *tr, RegionData *reg, MacroWorld *w,
                                  const GameSettings *settings, bool off_hand, TerrainToolInput input, bool *worked);
void qlcg_terrain_tools_cancel(TerrainRenderer *tr);
float qlcg_terrain_tool_progress(const TerrainRenderer *tr, bool off_hand);
bool qlcg_terrain_torch_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                               float reach,TerrainToolHit *hit);
bool qlcg_terrain_workbench_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                   float reach,TerrainToolHit *hit);
void qlcg_terrain_tools_draw(TerrainRenderer *tr, const MacroWorld *w, const float proj[16],
                             float daylight);
void qlcg_terrain_held_torch_prepare(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
    const GameSettings *s,const float proj[16],const float eye[3],const float right[3],
    const float up[3],const float forward[3]);
void qlcg_terrain_tools_free(TerrainRenderer *tr);

#endif
