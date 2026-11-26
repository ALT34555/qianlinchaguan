#ifndef QLCG_WORLD_CIV_PLACEMENT_H
#define QLCG_WORLD_CIV_PLACEMENT_H

#include "planet_macro.h"

typedef struct {
    int cell;
    float score;
} QlcgCivCandidate;

QlcgCivGeneration qlcg_civ_budget(const MacroWorld *w,bool home);
float qlcg_civ_habitability(const MacroWorld *w,int cell);
QlcgCivCandidate qlcg_civ_candidate(const MacroWorld *w,int cell,float habitability);
bool qlcg_civ_try_site(MacroWorld *w,int cell,int cx,int cz,int gap);
void qlcg_civ_assign_eras(MacroWorld *w,int first);
bool qlcg_civ_claim_initial(MacroWorld *w,TerritoryFaction *f,const char *salt,const char *name);
void qlcg_civ_place_candidates(MacroWorld *w,QlcgCivCandidate *cells,int count);
void qlcg_civ_era_quotas(uint32_t seed,int era,int placed,int quotas[QLCG_CIV_FUTURE+1]);

#endif
