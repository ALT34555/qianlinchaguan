#ifndef QLCG_WORLD_TOWN_H
#define QLCG_WORLD_TOWN_H
#include "systems/civilization/world_civ_habitat.h"
#include "systems/civilization/civ_content.h"

typedef struct { uint64_t chunks,population; double area_km2; } QlcgDistrictTotal;
int qlcg_district_base_owner(const MacroWorld *w,int cell,int cx,int cz);
int qlcg_district_shared_first(const MacroWorld *w,int cell);
int qlcg_district_shared_next(const MacroWorld *w,int id);
int qlcg_district_owner(const MacroWorld *w,int cx,int cz);
bool qlcg_district_build(MacroWorld *w,const QlcgCivRegions *regions);
double qlcg_district_area(const MacroWorld *w,int id);
double qlcg_district_habitable(const MacroWorld *w,int id);
bool qlcg_district_frontier(const MacroWorld *w,int id,int *cx,int *cz);
bool qlcg_district_index(MacroWorld *w);
void qlcg_district_free(MacroWorld *w);
void qlcg_district_transfer(MacroWorld *w,int cx,int cz,int from,int to);
void qlcg_district_claim_change(MacroWorld *w,int cx,int cz,int owner,int delta);
uint64_t qlcg_district_chunks(const MacroWorld *w,int id);
QlcgDistrictTotal qlcg_district_total(const MacroWorld *w,const TerritoryFaction *root);
QlcgDistrictTotal qlcg_world_district_total(const MacroWorld *w);
bool qlcg_seed_towns(MacroWorld *w,const QlcgCivRegions *regions);
bool qlcg_town_seed_farm(MacroWorld *w,const TerritoryFaction *f,int slot,int cx,int cz,int day,
                         const QlcgCropType *crop,const QlcgFarmlandType *type);
const QlcgCropType *qlcg_town_food_crop(const MacroWorld *w,int cell);
#endif
