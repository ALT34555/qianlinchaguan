/* 星球生成内部契约 */
#ifndef QLCG_WORLD_INTERNAL_H
#define QLCG_WORLD_INTERNAL_H

#include "planet_macro.h"
#include "world_coords.h"
#include "world_macro_ops.h"
#include "systems/world/infra/eng_deltas.h"
#include "systems/world/climate/world_climate.h"
#include "systems/civilization/world_civ.h"
#include "systems/world/gen/gen_workers.h"
#include <math.h>

extern const int        MACRO_SIZES[3];
extern const int        MACRO_SCALES[7];
extern const char      *FLOW_DIR_NAMES[8];

void qlcg_world_rebuild_atlas_generated(MacroWorld *w, const QlcgGenWorkers *workers);
void qlcg_world_atlas_rivers_free(MacroWorld *w);
void build_sphere_grid(MacroWorld *w);


#endif
