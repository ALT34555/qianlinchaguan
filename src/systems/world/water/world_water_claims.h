#ifndef QLCG_WORLD_WATER_CLAIMS_H
#define QLCG_WORLD_WATER_CLAIMS_H

#include "systems/world/planet_macro.h"
#include <stdio.h>

enum { QLCG_WATER_INHERIT=-2, QLCG_WATER_UNOWNED=-1 };

typedef struct {
    int x,z,body,piece;
    uint32_t shape;
    uint8_t kind;
} QlcgWaterKey;

typedef struct {
    QlcgWaterKey key;
    double x,z;
} QlcgWaterTarget;

typedef struct {
    QlcgWaterTarget target;
    int faction;
} QlcgWaterEntry;

typedef struct { int x,z,length; uint16_t faction; } QlcgSeaRun;
typedef struct { double x,z; uint32_t area; uint16_t faction; } QlcgSeaOverview;

enum { QLCG_WATER_RIVER_POINTS=9 };
typedef struct {
    double x,z,left_x,left_z,right_x,right_z;
} QlcgWaterSectionPoint;

bool qlcg_water_target(const MacroWorld *w,double x,double z,QlcgWaterTarget *out);
int qlcg_water_owner(const MacroWorld *w,const QlcgWaterTarget *target);
const TerritoryFaction *qlcg_water_territory_at(const MacroWorld *w,double x,double z);
bool qlcg_water_same_key(const QlcgWaterKey *a,const QlcgWaterKey *b);
bool qlcg_water_can_claim(const MacroWorld *w,const QlcgWaterTarget *target,int faction);
bool qlcg_water_expansion_candidate(const MacroWorld *w,int faction,QlcgWaterTarget *out);
int qlcg_water_override(const MacroWorld *w,const QlcgWaterTarget *target);
bool qlcg_water_set(MacroWorld *w,const QlcgWaterTarget *target,int faction);
void qlcg_water_transfer_faction(MacroWorld *w,int from,int to);
void qlcg_water_remove_faction(MacroWorld *w,int faction);
void qlcg_water_claims_free(MacroWorld *w);
void qlcg_water_shore_changed(MacroWorld *w,int x,int z);
void qlcg_water_district_changed(MacroWorld *w);
void qlcg_water_river_changed(MacroWorld *w,int cell);
void qlcg_water_bounds_changed(MacroWorld *w,double x0,double z0,double x1,double z1);

bool qlcg_water_seed_sea(MacroWorld *w);
bool qlcg_water_sea_seeded(const MacroWorld *w);
int qlcg_water_sea_range(int era);
const QlcgSeaRun *qlcg_water_sea_runs(const MacroWorld *w,size_t *count);
const QlcgSeaOverview *qlcg_water_sea_overview(const MacroWorld *w,size_t *count);
const QlcgWaterEntry *qlcg_water_entries(const MacroWorld *w,size_t *count);
bool qlcg_water_local_river(const MacroWorld *w,int cell,int source,double arc,
                            QlcgWaterTarget *target,QlcgWaterSectionPoint points[QLCG_WATER_RIVER_POINTS]);
bool qlcg_water_river_piece(const MacroWorld *w,const QlcgWaterKey *key,int offset,
                           QlcgWaterTarget *target,QlcgWaterSectionPoint points[QLCG_WATER_RIVER_POINTS]);
bool qlcg_water_lake_bounds(const MacroWorld *w,int body,double bounds[4]);
bool qlcg_water_claims_write(FILE *file,const MacroWorld *w);
bool qlcg_water_claims_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt,
                            char owners[MAX_FACTIONS][17]);

#endif
