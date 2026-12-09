#ifndef QLCG_DOLL_SIM_H
#define QLCG_DOLL_SIM_H
#include "doll_ai.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/model/buildings/camp_layout.h"
#include "systems/model/dolls/doll_model.h"

enum { QLCG_DOLL_RESIDENTS = 3 };
typedef struct {
    bool active,has_foot_y,terrain_target,has_model_base,flat_model_base;
    float dx,height,dz,foot_y,base_dx,base_dz;
} QlcgDollWorkPose;

typedef struct {
    uint32_t id;
    int slot,role,state;
    float x,z,yaw;
    bool moving,indoor;
    uint8_t motion;
    const char *type_id,*type_name;
    const QlcgDollType *type;
    QlcgDollDayKind day_kind;
    float scale,gait,gait_phase;
    QlcgDollBody body;
    QlcgDollWorkPose work;
} QlcgDollSample;

typedef struct {float speed,phase;} QlcgDollGait;
void qlcg_doll_update_gait(QlcgDollGait *gait,QlcgDollSample *sample,float distance,float dt);

QlcgDollDayKind qlcg_doll_day_kind(double unix_ms,int utc_offset_minutes);
unsigned qlcg_doll_profession_degree(const TerritoryFaction *faction);
const QlcgDollType *qlcg_doll_settlement_type(const TerritoryFaction *faction,int role,uint32_t id);
bool qlcg_doll_sample(const TerritoryFaction *f,int slot,double unix_ms,
                     int utc_offset_minutes,QlcgDollSample *out);
typedef struct {
    const TerritoryFaction *faction;
    const QlcgCulture *culture;
    QlcgSettlementPart parts[QLCG_SETTLEMENT_PARTS];
    QlcgFarmPlot plots[QLCG_CIV_FARMS];
    int part_count,plot_count;
    float yaw,cosine,sine,campfire[2],priest_center[2],field_station[2];
    uint32_t builder_slots;
    float worksites[QLCG_CIV_POP_MAX][3];
    bool has_world,has_altar,has_lot_fire,has_field_station;
} QlcgDollCamp;
QlcgDollDayKind qlcg_doll_camp_day_kind(const QlcgDollCamp *camp,double unix_ms,int utc_offset_minutes);
void qlcg_doll_prepare_camp(const MacroWorld *world,const TerritoryFaction *f,QlcgDollCamp *camp);
void qlcg_doll_refresh_camp(const MacroWorld *world,const TerritoryFaction *f,QlcgDollCamp *camp);
bool qlcg_doll_expedition_pose(const MacroWorld *world,const TerritoryFaction *faction,const QlcgDollType *type,
                              uint32_t resident,double unix_ms,float center_x,float radius,unsigned side,
                              QlcgDollAIResult *pose);
bool qlcg_doll_sample_camp(const QlcgDollCamp *camp,int slot,double unix_ms,
                          int utc_offset_minutes,QlcgDollSample *out);
bool qlcg_doll_sample_resident(const QlcgDollCamp *camp,int slot,int role,uint32_t id,double unix_ms,
                              int utc_offset_minutes,QlcgDollSample *out);
bool qlcg_doll_sample_town(const MacroWorld *w,const TerritoryFaction *f,int index,double unix_ms,
                           int offset,QlcgDollSample *out);
bool qlcg_doll_sample_world(const MacroWorld *world,const TerritoryFaction *f,int slot,double unix_ms,
                           int utc_offset_minutes,QlcgDollSample *out);
QlcgDollAction qlcg_doll_render_action(const QlcgDollSample *sample);
float qlcg_doll_render_phase(const QlcgDollSample *sample,double real_seconds);
void qlcg_doll_render_pose(const QlcgDollSample *sample,double real_seconds,float out[QLCG_DOLL_BONE_COUNT*16]);
void qlcg_doll_render_work_pose(const QlcgDollSample *sample,double real_seconds,float blend,
                                float out[QLCG_DOLL_BONE_COUNT*16]);
float qlcg_doll_labor_efficiency(const MacroWorld *w,const TerritoryFaction *f);
const char *qlcg_doll_state_name(int state);
#endif
