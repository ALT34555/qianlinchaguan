/* 气候与海平面求解契约 */
#ifndef QLCG_WORLD_CLIMATE_H
#define QLCG_WORLD_CLIMATE_H

#include "systems/world/planet_macro.h"

void calibrate_sea_level(MacroWorld *w);
bool solve_climate_and_hydrology(MacroWorld *w);

#endif
