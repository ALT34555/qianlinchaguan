/* 文明初始化与社区中心契约 */
#ifndef QLCG_WORLD_CIV_H
#define QLCG_WORLD_CIV_H

#include "systems/world/planet_macro.h"

bool build_initial_civilizations(MacroWorld *w);
bool build_initial_civilizations_for_load(MacroWorld *w);
void qlcg_world_seed_community_center(MacroWorld *owner, const TerritoryFaction *f, bool settle_free);

#endif
