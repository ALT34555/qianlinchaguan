/* 板块漂移碰撞与高度合成（tectonics） */
#ifndef QLCG_GEN_TECTONICS_H
#define QLCG_GEN_TECTONICS_H

#include "systems/world/planet_macro.h"
#include "gen_workers.h"

/* 生成板块骨架，写入 height/uplift 场 */
bool qlcg_gen_tectonics(MacroWorld *w, const QlcgGenWorkers *workers);
bool qlcg_gen_planar(MacroWorld *w, const QlcgGenWorkers *workers);
bool qlcg_spread_tectonic(const MacroWorld *w,const float *src,float width,float *out);

#endif
