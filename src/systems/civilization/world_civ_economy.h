#ifndef QLCG_WORLD_CIV_ECONOMY_H
#define QLCG_WORLD_CIV_ECONOMY_H
#include "systems/world/planet_macro.h"
#include "world_civ_warehouse.h"
#include <stdio.h>

enum { QLCG_CIV_ECON_SAVE_VERSION=8 };
enum { QLCG_CIV_LEVEL_MAX=9, QLCG_CIV_INITIAL_POPULATION=3, QLCG_CIV_FARMS=100, QLCG_CIV_POP_MAX=QLCG_CORE_RESIDENTS, QLCG_CIV_RESOURCE_MAX=1000000 };
enum { CIV_BLOCK_NONE,CIV_BLOCK_FLAG,CIV_BLOCK_FOOD,CIV_BLOCK_MATERIALS,
       CIV_BLOCK_POPULATION,CIV_BLOCK_LAND_LIMIT,CIV_BLOCK_LEVEL_LIMIT };
typedef struct {
    int population,capacity,food,materials,energy,farm_count;
    int expansion_used,expansion_limit;
    uint64_t land_chunks;
    int level,starvation_days;
    int expand_block,upgrade_block;
    int food_reserve,daily_food,foragers;
    int adult_energy,building_energy,carpenters,masons,builders;
    uint32_t revision;
    uint64_t total_population;
} QlcgCivEconomySnapshot;
typedef struct {
    int plot,id,cx,cz;
    float x,z,width,depth,work_x,work_z,yaw;
    int stage,season;
    const char *crop_id;
    const char *farm_type_id;
    const char *plant_id;
    bool seasonal_garden;
} QlcgFarmPlot;
typedef struct { int cx,cz,part; float x,z,yaw; } QlcgWorkstation;
typedef struct {
    uint32_t slots;
    int carpenters,masons;
    QlcgWorkstation workers[QLCG_CIV_POP_MAX];
} QlcgConstructionCrew;
const QlcgConstructionCrew *qlcg_civ_construction_crew(const MacroWorld *w,const TerritoryFaction *f);
typedef struct { int food,materials,population; } QlcgCivCost;
typedef struct {
    const MacroWorld *owner;
    const TerritoryFaction *faction;
    int cx,cz,cell,type;
} QlcgCivTerritory;

typedef enum { CIV_CURRENCY,CIV_RARE_ITEM } QlcgCivStockKind;
typedef struct { char id[64]; int amount; QlcgCivStockKind kind; } QlcgCivStockEntry;

const QlcgCivStockEntry *qlcg_civ_stock(const MacroWorld *w,const TerritoryFaction *f,size_t *count);
bool qlcg_civ_stock_change(MacroWorld *w,const TerritoryFaction *f,QlcgCivStockKind kind,const char *id,int delta);
int qlcg_civ_food(const MacroWorld *w,const TerritoryFaction *f);
int qlcg_civ_materials(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_materials_change(MacroWorld *w,const TerritoryFaction *f,int delta);
bool qlcg_civ_energy_change(MacroWorld *w,const TerritoryFaction *f,int delta);
bool qlcg_civ_spend_road_budget(MacroWorld *w,const TerritoryFaction *f,int materials,int energy);
int qlcg_civ_farm_chunks(const MacroWorld *w,const TerritoryFaction *f,int (*out)[2],int capacity);
bool qlcg_civ_food_transfer(MacroWorld *w,const TerritoryFaction *f,int *carried,int amount);
void qlcg_civ_rekey_household(MacroWorld *w,const TerritoryFaction *f,const char *old_uid);
void qlcg_civ_clear_household(MacroWorld *w,const TerritoryFaction *f);
void qlcg_civ_economy_found(MacroWorld *w,const TerritoryFaction *f,int day,int food,int materials);
bool qlcg_civ_submit(MacroWorld *w,const TerritoryFaction *f,Inventory *inventory,InventoryPosition position);
bool qlcg_civ_reap_at(MacroWorld *world,float wx,float wz,bool commit);
bool qlcg_civ_economy_update(MacroWorld *w,int previous_day,int current_day,bool simulate);
void qlcg_civ_temple_observances(MacroWorld *w,double unix_ms);
void qlcg_civ_economy_free(MacroWorld *w);
bool qlcg_civ_economy_has_household(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_economy_ensure(MacroWorld *w);
bool qlcg_civ_household_seed_town(MacroWorld *w,const TerritoryFaction *f,int energy_bonus);
void qlcg_civ_transfer_farm(MacroWorld *w,int cx,int cz,int from,int to);
uint32_t qlcg_civ_economy_revision(const MacroWorld *w);
bool qlcg_civ_economy_snapshot(const MacroWorld *w,const TerritoryFaction *f,QlcgCivEconomySnapshot *out);
bool qlcg_civ_jurisdiction_at(const MacroWorld *w,int cx,int cz,QlcgCivTerritory *out);
bool qlcg_civ_territory_at(const MacroWorld *w,int cx,int cz,QlcgCivTerritory *out);
bool qlcg_civ_economy_at(const MacroWorld *w,int cx,int cz,const MacroWorld **owner,
                       const TerritoryFaction **f,QlcgCivEconomySnapshot *out);
void qlcg_civ_farm_offset(float yaw,int slot,int *dx,int *dz);
int qlcg_civ_farms(const MacroWorld *w,const TerritoryFaction *f,QlcgFarmPlot *out,int capacity);
bool qlcg_civ_territory_farm(const QlcgCivTerritory *territory,QlcgFarmPlot *out);
bool qlcg_civ_farm_at(const MacroWorld *w,int cx,int cz,QlcgFarmPlot *out);
int qlcg_civ_farm_chunk_type(const MacroWorld *w,int cx,int cz);
/* farm_type小于0时查询农田 */
int qlcg_civ_artificial_chunk_type(const MacroWorld *w,int cx,int cz,int known_farm_type);
uint32_t qlcg_civ_farms_revision(const MacroWorld *w);
void qlcg_civ_economy_invalidate_farms(MacroWorld *w,bool land);
QlcgCivCost qlcg_civ_expand_cost(void);
QlcgCivCost qlcg_civ_plan_cost(int work,int new_claims);
int qlcg_civ_economy_commit_plan(MacroWorld *w,const TerritoryFaction *f,int work,int new_claims,
                                 bool use_warehouse,bool (*apply)(void *),void *context);
int qlcg_civ_economy_pay_plan(MacroWorld *world,const TerritoryFaction *f,int work,int new_claims);
QlcgCivCost qlcg_civ_upgrade_cost(int level);
int qlcg_civ_economy_expand_block(const MacroWorld *w,const TerritoryFaction *f);
int qlcg_civ_economy_upgrade_block(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_economy_pay_expand(MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_economy_pay_upgrade(MacroWorld *w,const TerritoryFaction *f);
bool qlcg_civ_economy_ration(const MacroWorld *w,const TerritoryFaction *f,int utc_day);
bool qlcg_civ_economy_credit_harvest(MacroWorld *w,const TerritoryFaction *f,int food,int wood,int fiber);
int qlcg_civ_expansion_budget_used(const MacroWorld *w,const TerritoryFaction *f);
void qlcg_civ_restore_expansion_budget(MacroWorld *w,const TerritoryFaction *f,int used);
void qlcg_civ_population_changed(MacroWorld *w,const TerritoryFaction *f);
int qlcg_civ_npc_count(const MacroWorld *w,const TerritoryFaction *f);
float qlcg_civ_economy_labor_scale(const MacroWorld *w,const TerritoryFaction *f);
float qlcg_civ_labor_efficiency(const MacroWorld *w,const TerritoryFaction *f);
const char *qlcg_civ_economy_block_name(int block);
bool qlcg_civ_economy_write(FILE *file,const MacroWorld *w);
bool qlcg_civ_economy_read(FILE *file,long limit,MacroWorld *w);
bool qlcg_civ_economy_read_mem(const void *data,size_t size,MacroWorld *w);
#endif
