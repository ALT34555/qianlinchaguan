#ifndef QLCG_WORLD_CIV_INTERNAL_H
#define QLCG_WORLD_CIV_INTERNAL_H
#include "world_civ_economy.h"
#include "world_water_claims.h"
#include "../civilization/civ_content.h"
typedef struct {
    int active,cx,cz,age,last_harvest,stage,season,stress_days;
    char farm_type_id[QLCG_CIV_TYPE_ID],crop_id[QLCG_CIV_TYPE_ID];
    uint32_t surface_revision,delta_version;
    float dry_yaw;
    bool dry_sampled,dry;
} CivFarm;

typedef struct {
    char uid[17];
    int initialized,population,food,materials,energy,last_day,starvation,growth_days,work_days,expanded,harvests,cycle_days;
    QlcgCivStockEntry *stock;
    uint16_t stock_count;
    QlcgWarehouseEntry *warehouse;
    size_t warehouse_count,warehouse_capacity;
    QlcgCivDeficitPrompt deficit;
    int32_t watch_day;
    uint64_t touch_serial;
    CivFarm farms[QLCG_CIV_FARMS];
    bool crew_ready,start_pending;
    struct {
        bool blocked;
        int jdn;
        uint32_t land,claims,work,farms,caravans;
    } temple_site;
    uint32_t crew_land,crew_work,carpenter_slots,mason_slots;
    QlcgConstructionCrew crew;
} CivHousehold;

struct CivEconomy {
    uint32_t revision,farm_revision,building_revision;
    uint64_t touch_clock;
    bool buildings_cached;
    int building_energy[MAX_FACTIONS];
    CivHousehold factions[MAX_FACTIONS];
};

const QlcgCropType *qlcg_town_food_crop(const MacroWorld *w,int cell);
CivHousehold *qlcg_civ_household_mut(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_has_community_center(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_type_id_valid(const char *id);
bool qlcg_civ_stock_change_raw(CivHousehold *h,QlcgCivStockKind kind,const char *id,int delta);
int qlcg_civ_food_reserve(const MacroWorld *w,const TerritoryFaction *f,const CivHousehold *h);
bool qlcg_civ_warehouse_convert_if(MacroWorld *w,CivHousehold *h,int food,int materials,
                                  bool (*apply)(void *),void *context);
int qlcg_civ_pay_cost(MacroWorld *w,const TerritoryFaction *f,QlcgCivCost cost,int new_claims,bool growth,
                     bool use_warehouse,bool (*apply)(void *),void *context);
bool qlcg_civ_warehouse_reserve(CivHousehold *h,size_t needed);
const char *qlcg_civ_ore_item_id(const char *stock_id);
bool qlcg_civ_warehouse_change_ore(CivHousehold *h,const char *stock_id,int delta);
bool qlcg_civ_warehouse_rebuild_ore_stock(CivHousehold *h);

bool qlcg_civ_clone_ledger(CivHousehold *out,const CivHousehold *source);
bool qlcg_civ_merge_ledger(CivHousehold *target,const CivHousehold *source);
struct QlcgDollLifeCamp;
bool qlcg_civ_merge_detached_stores(CivHousehold *target,const struct QlcgDollLifeCamp *camp);
void qlcg_civ_transfer_farm(MacroWorld *w,int cx,int cz,int from,int to);

typedef struct {
    MacroWorld *world;
    int faction,x,z,cell;
    QlcgWaterTarget water;
} QlcgCivExpansion;
bool qlcg_civ_expansion_candidate(MacroWorld *w,const TerritoryFaction *f,QlcgCivExpansion *claim);
bool qlcg_civ_expansion_commit(QlcgCivExpansion *claim,const TerritoryFaction *f,bool warehouse);

#endif
