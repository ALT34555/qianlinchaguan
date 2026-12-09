#ifndef QLCG_WORLD_SETTLEMENT_H
#define QLCG_WORLD_SETTLEMENT_H
#include "systems/world/planet_macro.h"
#include "systems/world/contract/world_doll_hooks.h"

#include "systems/model/buildings/camp_layout.h"
#include "systems/model/buildings/building_model.h"
#include "systems/model/dolls/doll_model.h"

#define QLCG_FLAG_INTERACT_REACH 6.0f
#define QLCG_SETTLEMENT_PLAZA_X 9.6f
#define QLCG_SETTLEMENT_SLOPE_STEP 3.0f
#define QLCG_WORKBENCH_MODEL "house_0004_yard_1_fishing_bench"
#define QLCG_WORKBENCH_SCALE .4f
#define QLCG_SEAT_REACH 3.2f
typedef struct {
    QlcgSeatKind kind;
    float x,y,z,floor,yaw;
    bool occupied;
} QlcgSeatMount;

bool qlcg_settlement_auto_tea(const MacroWorld *world,const RegionData *chunk,
                              const TerritoryFaction *faction,QlcgSettlementChair *out);
const TerritoryFaction *qlcg_settlement_chunk(const MacroWorld *w,int cx,int cz);
int qlcg_settlement_claim_type(const MacroWorld *w,int cx,int cz);
float qlcg_settlement_yaw(const TerritoryFaction *f);
int qlcg_settlement_layout(const TerritoryFaction *f,QlcgSettlementPart parts[QLCG_SETTLEMENT_PARTS]);
bool qlcg_settlement_clearing(float yaw,float x,float z,float padding);
bool qlcg_settlement_cleared(const TerritoryFaction *f,float x,float z,float padding);
bool qlcg_settlement_base(const RegionData *chunk,float x,float z,float *height,float *dx,float *dz);
bool qlcg_settlement_part_base(const RegionData *chunk,const QlcgSettlementPart *part,float *y,float *dx,float *dz);
typedef struct { float intercept,step; uint8_t mode; } QlcgGroundPose;
QlcgGroundPose qlcg_settlement_ground_pose(const RegionData *chunk,const QlcgSettlementPart *part,
    const QlcgBuildingModel *model,unsigned index);
float qlcg_settlement_ground_y(const RegionData *chunk,const QlcgSettlementPart *part,
    QlcgGroundPose pose,float x,float y,float z,float fallback);
float *qlcg_settlement_grounded_positions(const RegionData *chunk,const QlcgSettlementPart *part,
    const QlcgBuildingModel *model,float base,float dx,float dz);
QlcgSeatKind qlcg_settlement_seat_socket(const char *name);
bool qlcg_settlement_fire_socket(const char *name);
float qlcg_settlement_wick_height(const char *name);
float qlcg_settlement_flame_height(const char *unit_id);
bool qlcg_settlement_yard_footprint(const QlcgSettlementPart *part,float center[2],float half[2]);
bool qlcg_settlement_blocked(const RegionData *reg,float x,float feet,float z,float height,float half);
bool qlcg_settlement_blocked_at(const RegionData *reg,float x,float feet,float z,float height,float half,
                                float workbench[3]);
bool qlcg_settlement_trace(const RegionData *reg,float x,float y,float z,float workbench[3],QlcgSeatMount *seat);
bool qlcg_settlement_seat_at(const RegionData *reg,float x,float y,float z,QlcgSeatMount *seat);
float qlcg_settlement_landing(const RegionData *reg,float x,float z,float from,float to,float half);
float qlcg_settlement_ceiling(const RegionData *reg,float x,float z,float from,float to,float half);
#endif
