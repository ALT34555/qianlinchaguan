/* 宏观图集区域重建与脏区契约 */
#ifndef QLCG_WORLD_MACRO_OPS_H
#define QLCG_WORLD_MACRO_OPS_H

#include "planet_macro.h"

typedef enum { MACRO_RIVERS_UNCHANGED, MACRO_RIVERS_WATER, MACRO_RIVERS_FLOW } MacroRiverUpdate;

int  qlcg_macro_rects(const MacroWorld *w, double x0, double z0, double x1, double z1,
                      MacroCellRect rects[2]);
void qlcg_world_rebuild_atlas_region(MacroWorld *w, const MacroCellRect *rects, int count,
                                     MacroRiverUpdate rivers);
void qlcg_world_macro_surface_dirty(MacroWorld *w, uint32_t before_delta, uint32_t before_surface,
                                      double x0, double z0, double x1, double z1);

#endif
