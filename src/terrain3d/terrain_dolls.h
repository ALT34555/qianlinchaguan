#ifndef QLCG_TERRAIN_DOLLS_H
#define QLCG_TERRAIN_DOLLS_H
#include "terrain_visual.h"
bool qlcg_terrain_dolls_near(const TerrainRenderer *tr,float reach);
#define QLCG_DOLL_INTERACT_REACH 20.0f
#include "../systems/dolls/doll_dialogue.h"
void qlcg_terrain_dolls_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,const TerrainVisualFrame *frame);
bool qlcg_terrain_avatar_hand_pose(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
    const GameSettings *s,double now,float main_wrist[3],float *scale);
bool qlcg_terrain_doll_pose(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                            const TerrainDollRef *ref,float pose[5]);
bool qlcg_terrain_dolls_probe(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,const float direction[3],float limit,AimProbeResult *result);
bool qlcg_terrain_dolls_pick(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                             const float direction[3],float limit,bool strike,AimProbeResult *result);
void qlcg_terrain_doll_impact(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                             TerrainDollRef ref,int damage,bool numbers);
enum { QLCG_DOLL_MARKERS_MAX=48 };
typedef struct {
    float x,y,hit_fraction,progress;
    int grade,damage,lane;
    bool broken;
} TerrainDollMarker;
int qlcg_terrain_doll_markers(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                             TerrainDollMarker markers[QLCG_DOLL_MARKERS_MAX]);
uint64_t qlcg_terrain_dolls_revision(const TerrainRenderer *tr);
bool qlcg_terrain_dolls_watch_response(const TerrainRenderer *tr,const TerrainDollRef *resident,
                                        int *state,float position[3]);
bool qlcg_terrain_dolls_take_speech(TerrainRenderer *tr,QlcgDollSpeech *speech);
void qlcg_terrain_dolls_free(TerrainRenderer *tr);
#endif
