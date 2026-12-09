/* 水文主体，对齐 hydrology.mjs */
#ifndef QLCG_HYDROLOGY_GENERATE_H
#define QLCG_HYDROLOGY_GENERATE_H

#include "systems/world/planet_macro.h"

/* 填洼→汇流，写 height/water/flow */
bool qlcg_build_hydrology(MacroWorld *w);

#endif
