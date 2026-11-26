#ifndef QLCG_WORLD_POLITY_H
#define QLCG_WORLD_POLITY_H
#include "planet_macro.h"

bool qlcg_polity_derive(TerritoryFaction *factions,int count);
bool qlcg_polity_stronger(const MacroWorld *w,int a,int b);
int64_t qlcg_polity_distance(const MacroWorld *w,int a,int b);
bool qlcg_polity_contact(const MacroWorld *w,int a,int b,int64_t distance2);
bool qlcg_polity_density(MacroWorld *w,int layers);
bool qlcg_polity_jurisdictions(MacroWorld *w);
bool qlcg_polity_jurisdictions_with_regions(MacroWorld *w,const struct QlcgCivRegions *regions);
bool qlcg_polity_generate(MacroWorld *w,int layers);
void qlcg_polity_disband(MacroWorld *w,const char *uid);
void qlcg_polity_summary(MacroWorld *w);
const TerritoryFaction *qlcg_polity_at_depth(const MacroWorld *w,const TerritoryFaction *flag,int depth);
const TerritoryFaction *qlcg_polity_root(const MacroWorld *w,const TerritoryFaction *f);
#endif
