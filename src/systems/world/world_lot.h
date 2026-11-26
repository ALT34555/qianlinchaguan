#ifndef QLCG_WORLD_LOT_H
#define QLCG_WORLD_LOT_H
#include "world_civ_economy.h"
#include "model/building_model.h"
#include "model/camp_layout.h"
#include "../civilization/civ_content.h"

enum { LOT_MAX_SIDE=16 };
enum { LOT_LAND=9000, LOT_CUSTOM=9002, LOT_PRESET=9003, LOT_FLAG=9001 };
enum { LOT_TEA=10000, LOT_FENCE, LOT_STONE_WALL, LOT_STEPS, LOT_DECK, LOT_LAMP, LOT_TIMBER, LOT_PLASTER, LOT_GATE, LOT_WIDE_GATE,
       LOT_WOOD_CHAIR, LOT_STUMP, LOT_STONE_TEA, LOT_TEA_SHELTER, LOT_POT, LOT_MODEL_END };
typedef enum { QLCG_FLAG_NONE, QLCG_FLAG_BARE, QLCG_FLAG_BUILDING, QLCG_FLAG_READY } QlcgFlagPhase;
typedef struct {
    QlcgFlagPhase phase;
    int level;
    float x,z;
    double complete_day;
    bool has_model;
} QlcgFlagSite;
typedef struct {
    int type,pack,turn,count;
    uint32_t seed,revision,work_revision;
    /* 矩形尺寸减一与相对区块偏移。 */
    uint8_t extra_x,extra_z,offset_x,offset_z;
    bool flag_moved,farm_frozen,has_chair,natural_camp;
    float camp_yaw;
    float chair_x,chair_z,chair_yaw;
    uint8_t farm_stage,farm_season;
    float farm_yaw;
    bool farm_sown;
    int32_t farm_sown_day;
    float flag_x,flag_z;
    uint8_t flag_phase,flag_level;
    bool flag_underlay_land,flag_default_camp;
    double flag_complete_day;
    char crop[QLCG_CIV_TYPE_ID];
    QlcgSettlementPart *parts;
} QlcgLot;
typedef struct QlcgLotEntry {
    int cx,cz,faction;
    double expires;
    QlcgLot lot;
    struct QlcgLotEntry *next,*prev;
} QlcgLotEntry;

bool qlcg_flag_site_get(const MacroWorld *world,int cx,int cz,QlcgFlagSite *out);
bool qlcg_flag_site_seed(MacroWorld *owner,const TerritoryFaction *f);
bool qlcg_flag_site_can_claim(const MacroWorld *owner,float wx,float wz);
bool qlcg_flag_site_claim(MacroWorld *owner,int faction,float wx,float wz);
int qlcg_flag_site_build_cost(void);
bool qlcg_flag_site_build(MacroWorld *world,int cx,int cz);
bool qlcg_flag_site_can_move(const MacroWorld *world,int cx,int cz,int tx,int tz,float x,float z);
bool qlcg_flag_site_move(MacroWorld *world,int cx,int cz,int tx,int tz,float x,float z);
void qlcg_flag_sites_advance(MacroWorld *owner,double game_day);

const QlcgLot *qlcg_lot_local(const MacroWorld *owner,int cx,int cz);
const QlcgLot *qlcg_lot_at(const MacroWorld *world,int cx,int cz);
const QlcgLot *qlcg_lot_scene_at(const MacroWorld *world,int cx,int cz);
const QlcgLot *qlcg_lot_neighbor(const MacroWorld *world,const QlcgLot *lot,int cx,int cz,int dx,int dz);
bool qlcg_lot_copy(QlcgLot *out,const QlcgLot *source);
const QlcgLotEntry *qlcg_lot_entry(const MacroWorld *owner,int cx,int cz);
bool qlcg_lot_swap_entry(MacroWorld *owner,int cx,int cz,QlcgLotEntry **snapshot);
void qlcg_lot_accept_plan(MacroWorld *owner,int cx,int cz,bool instant);
bool qlcg_lot_exchange(MacroWorld *world,int cx,int cz,QlcgLotEntry **entry);
bool qlcg_lot_commit(MacroWorld *world,int cx,int cz,const QlcgLot *replacement);
bool qlcg_lot_preset(QlcgLot *lot,int pack,uint32_t seed,int turn);
const QlcgBuildingModel *qlcg_lot_model(int id);
void qlcg_lot_start_part(QlcgSettlementPart *part);
void qlcg_lot_start_project(QlcgLot *lot);
bool qlcg_lot_scene_part(const QlcgSettlementPart *parts,int index,QlcgSettlementPart *out);
int qlcg_lot_crew_limit(int level);
void qlcg_lot_work_amount(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot,int *total,int *left);
void qlcg_lot_assign_crew(const MacroWorld *owner,const TerritoryFaction *f,uint32_t carpenters,uint32_t masons,QlcgConstructionCrew *crew);
void qlcg_lot_work_day(MacroWorld *owner,const QlcgConstructionCrew *crew);
int qlcg_lot_part_price(int model,float scale);
int qlcg_lot_price(const QlcgLot *lot);
int qlcg_lot_energy_level(int sockets);
int qlcg_lot_energy(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot,int *sockets);
bool qlcg_lot_is_seat(int model);
bool qlcg_lot_is_wall(int model);
void qlcg_lot_models_init(void);
void qlcg_lot_models_free(void);
bool qlcg_lot_fits(const QlcgLot *lot,const QlcgSettlementPart *part);
bool qlcg_lot_overlaps(const QlcgLot *lot,const QlcgSettlementPart *part,int ignore);
bool qlcg_lot_placeable(const QlcgLot *lot,const QlcgSettlementPart *part,int ignore);
int qlcg_lot_pick(const QlcgLot *lot,float x,float z,float pad);
bool qlcg_lot_socket(const QlcgSettlementPart *room,QlcgSettlementPart *door);
bool qlcg_lot_door(const QlcgLot *lot,QlcgSettlementPart *door);
bool qlcg_lot_put(QlcgLot *lot,QlcgSettlementPart part,int index);
void qlcg_lot_remove(QlcgLot *lot,int index);
/* 以阵营为中心返回设施（含跨缝地块） */
bool qlcg_lot_facility(const MacroWorld *w,const TerritoryFaction *f,bool tea,QlcgSettlementPart *out);
bool qlcg_lot_altar(const MacroWorld *w,const TerritoryFaction *f,float *x,float *z);
bool qlcg_lot_on_altar(const MacroWorld *w,const TerritoryFaction *f,float x,float z);
bool qlcg_lot_altar_site(const MacroWorld *w,const TerritoryFaction *f,int *cx,int *cz);
bool qlcg_lot_build_altar(MacroWorld *w,const TerritoryFaction *f,int cx,int cz,uint32_t seed);
int qlcg_lot_homes(const MacroWorld *w,const TerritoryFaction *f,QlcgSettlementPart *out,int cap);
bool qlcg_lot_farm(const QlcgLot *lot,const QlcgCivTerritory *territory,QlcgFarmPlot *out);
bool qlcg_lot_reap(MacroWorld *owner,const QlcgCivTerritory *t,const QlcgLot *lot,const QlcgFarmPlot *plot,bool commit);
bool qlcg_lot_abandon(MacroWorld *world,TerritoryFaction *f,double life_day,double unix_ms);
void qlcg_lot_claimed(MacroWorld *world,int cx,int cz,int faction);
void qlcg_lot_expire(MacroWorld *world,double day);
void qlcg_lot_finish_seeding(MacroWorld *w);
void qlcg_lot_free(MacroWorld *world);
bool qlcg_lot_write(FILE *file,const MacroWorld *world);
bool qlcg_lot_read(FILE *file,long limit,MacroWorld *world);
#endif
