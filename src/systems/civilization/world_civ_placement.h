#ifndef QLCG_WORLD_CIV_PLACEMENT_H
#define QLCG_WORLD_CIV_PLACEMENT_H

#include "systems/world/planet_macro.h"
#include <math.h>

typedef struct {
    int cell;
    float score;
} QlcgCivCandidate;

enum { FLAG_CACHE_SIDE=16 };
typedef struct {
    int x,z;
    float height;
    bool valid;
} QlcgFlagHeight;

typedef struct {
    QlcgFlagHeight points[FLAG_CACHE_SIDE][FLAG_CACHE_SIDE];
} QlcgFlagSurvey;

typedef struct {
    QlcgFlagSurvey *survey;
    uint16_t by_z[MAX_FACTIONS];
} QlcgCivPlacement;

static inline float qlcg_civ_climate_score(const MacroWorld *w,int cell) {
    return 100.f-2.4f*fabsf(w->temperature[cell]-20.f)-45.f*fabsf(w->moisture[cell]-.62f);
}

float qlcg_civ_habitability(const MacroWorld *w,int cell);
bool qlcg_natural_center_terrain_cached(const MacroWorld *w,int cx,int cz,QlcgFlagSurvey *survey);
void qlcg_civ_placement_init(const MacroWorld *w,QlcgCivPlacement *placement,QlcgFlagSurvey *survey);
bool qlcg_civ_try_site(MacroWorld *w,int cell,int cx,int cz,int gap,QlcgCivPlacement *placement);
void qlcg_civ_assign_eras(MacroWorld *w,int first);
bool qlcg_civ_claim_initial(MacroWorld *w,TerritoryFaction *f,const char *salt,const char *name);
void qlcg_civ_era_quotas(uint32_t seed,int era,int placed,int quotas[QLCG_CIV_FUTURE+1]);

#endif
