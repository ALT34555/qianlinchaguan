/* 地表与工程的内部契约 */
#ifndef QLCG_SURFACE_INTERNAL_H
#define QLCG_SURFACE_INTERNAL_H

#include "systems/world/planet_macro.h"
#include "surface_sample.h"
#include "systems/world/infra/eng_deltas.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/settlement/world_farm_surface.h"
#include "surface_guild.h"

void qlcg_surface_apply_deltas(const MacroWorld *w,float wx,float wz,
                                float *h,float *wl,float *wet,float *desert,float *forest);
int   qlcg_lake_shore_at(const MacroWorld *w, float wx, float wz, float *out_level, float *out_d);

typedef struct {
    const RegionData *reg;
    QlcgClimateSeason cs;
    const TerritoryFaction *settlement;
    const QlcgLot *lot,*neighbors[9];
    const MacroWorld *road_world;
    QlcgFarmSurface farm;
    QlcgGuildShape guild_shapes[QLCG_GUILD_BOX_MAX];
    int guild_shape_n,zone_cached,scatter_pool[96],scatter_pool_n;
    int passes,stride,rock_material,row;
    float half,camp_yaw;
    float caravan_half;
    VegetationDensity density;
} ScatterJob;
void qlcg_surface_clear_guild_plants(const ScatterJob *job, RegionData *reg);

#endif
