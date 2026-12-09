/* 河谷走廊（对齐 macroValleys） */
#ifndef QLCG_GEN_VALLEYS_H
#define QLCG_GEN_VALLEYS_H

#include "systems/world/planet_macro.h"
#include "gen_workers.h"

/* 下切河谷并写入水力摩擦系数 */
void qlcg_macro_valleys(MacroWorld *w, const QlcgGenWorkers *workers);

#endif
