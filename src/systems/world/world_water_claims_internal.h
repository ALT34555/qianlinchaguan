#ifndef QLCG_WORLD_WATER_CLAIMS_INTERNAL_H
#define QLCG_WORLD_WATER_CLAIMS_INTERNAL_H
#include "world_water_claims.h"

typedef struct {
    QlcgWaterKey key;
    double bounds[4];
    int faction;
    uint32_t revision;
} QlcgWaterShore;

struct QlcgWaterClaims {
    QlcgSeaRun *sea;
    size_t sea_count;
    QlcgSeaOverview *sea_overview;
    size_t sea_overview_count;
    uint32_t *sea_next;
    size_t sea_index_capacity;
    uint32_t first_run[MAX_FACTIONS],explicit_count[MAX_FACTIONS];
    QlcgWaterEntry *entries;
    size_t count,capacity;
    QlcgWaterShore *shores;
    uint32_t *shore_changes;
    int *coastal_next;
    int first_coast[MAX_FACTIONS];
    uint32_t coastal_revision;
    bool sea_seeded;
};

struct QlcgWaterClaims *qlcg_water_claims_ensure(MacroWorld *w);
int qlcg_water_compare_keys(const QlcgWaterKey *a,const QlcgWaterKey *b);
int qlcg_water_land_owner(const MacroWorld *w,int cx,int cz);
int qlcg_water_sea_owner(const MacroWorld *w,int cx,int cz);
void qlcg_water_sea_index(struct QlcgWaterClaims *claims);
float qlcg_water_coast_height(const MacroWorld *w,int cx,int cz);
bool qlcg_water_ai_coast(const MacroWorld *w,int faction,QlcgWaterTarget *target);
void qlcg_water_bounds_changed(MacroWorld *w,double x0,double z0,double x1,double z1);

#endif
