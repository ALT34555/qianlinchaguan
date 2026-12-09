#ifndef QLCG_CAVE_SPELEOTHEMS_H
#define QLCG_CAVE_SPELEOTHEMS_H

struct RegionData;
struct MacroWorld;
void qlcg_cave_speleothem_props(struct RegionData *reg);
void qlcg_cave_gravel_props(struct RegionData *reg,const struct MacroWorld *world,int season);

#endif
