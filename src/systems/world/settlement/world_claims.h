#ifndef QLCG_WORLD_CLAIMS_H
#define QLCG_WORLD_CLAIMS_H

#include "systems/world/planet_macro.h"
enum { QLCG_CENTER_CHUNK = 2, QLCG_TERRITORY_CHUNK = 1, QLCG_MAX_CHUNK_CLAIMS = MAX_FACTIONS * 128 };
typedef struct {
    int cx,cz;
    uint32_t next,prev;
    uint16_t faction;
    uint8_t type,edges,blocked_edges;
} QlcgChunkClaim;

typedef struct {int cx,cz;} QlcgVacancy;
const QlcgVacancy *qlcg_claims_vacancies(const MacroWorld *w,size_t *count);
bool qlcg_claims_vacant(const MacroWorld *w,int cx,int cz);
bool qlcg_claims_set_vacant(MacroWorld *w,int cx,int cz,bool vacant);
extern const int qlcg_claim_directions[4][2];
const QlcgChunkClaim *qlcg_claims_list(const MacroWorld *w,size_t *count);
const QlcgChunkClaim *qlcg_claims_first(const MacroWorld *w,int faction);
const QlcgChunkClaim *qlcg_claims_at(const MacroWorld *w,int cx,int cz);
bool qlcg_claims_canonical(const MacroWorld *w,int *cx,int cz);
bool qlcg_claims_reserve(MacroWorld *w,size_t count);
void qlcg_claims_clear(MacroWorld *w);
void qlcg_claims_free(MacroWorld *w);
bool qlcg_claims_copy_for_edit(MacroWorld *world,struct WorldClaims **original);
void qlcg_claims_dispose(struct WorldClaims *claims);
bool qlcg_claims_plan(MacroWorld *world,int cx,int cz,int faction,bool claimed);
void qlcg_claims_apply_land(MacroWorld *world,int cx,int cz,int faction,bool claimed);
bool qlcg_claims_add(MacroWorld *w,int cx,int cz,int faction,int type);
bool qlcg_claims_transfer(MacroWorld *w,int cx,int cz,int from,int to,int type);
bool qlcg_claims_relocate_center(MacroWorld *w,int faction,int cx,int cz,int tx,int tz);
bool qlcg_claims_seed(MacroWorld *w,const TerritoryFaction *f);
bool qlcg_claims_refresh_center_cell(MacroWorld *w,int cell);
bool qlcg_natural_center_terrain(const MacroWorld *w,int cx,int cz);
void qlcg_claims_remove_faction(MacroWorld *w,int faction,uint32_t day);
bool qlcg_claims_release(MacroWorld *w,int cx,int cz,int faction);
bool qlcg_claims_candidate(MacroWorld *w,int faction,int *cx,int *cz);
bool qlcg_claims_land(const MacroWorld *w,int cx,int cz);
int qlcg_claims_count(const MacroWorld *w,int faction);
#endif
