#ifndef QLCG_DOLL_CAVE_H
#define QLCG_DOLL_CAVE_H

#include "systems/world/caves/cave_sites.h"
#include "systems/world/planet_macro.h"
#include <stdbool.h>
#include <stdint.h>

bool qlcg_doll_cave_weather(const MacroWorld *world,int cx,int cz,int64_t minute,float *temperature);
bool qlcg_doll_cave_mine_ready(const MacroWorld *world,const QlcgCaveVisit *visit,CavePoint feet);
int qlcg_doll_cave_mine_element(const MacroWorld *world,const QlcgCaveVisit *visit,CavePoint feet);
bool qlcg_doll_cave_mine_depleted(const MacroWorld *world,const QlcgCaveVisit *visit);

#endif
