/* 宏观取岛（对齐 macro-islands） */
#ifndef QLCG_GEN_ISLANDS_H
#define QLCG_GEN_ISLANDS_H

#include "systems/world/planet_macro.h"

/* 在深海里按概率抽取岛屿，返回岛屿数 */
int qlcg_raise_macro_islands(MacroWorld *w);

#endif
