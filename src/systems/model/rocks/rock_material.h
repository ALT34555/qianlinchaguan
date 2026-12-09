/* 岩石材料：编号索引与几何缓存 */
#ifndef QLCG_ROCK_MATERIAL_H
#define QLCG_ROCK_MATERIAL_H

#include "rock_builder.h"
#include "systems/model/rocks/caves/rock_speleothem.h"
#include "systems/world/ecology/decoration_collision.h"

enum {
    ROCK_ORE_ARCH_BASE=240, ROCK_ORE_KINDS=3, ROCK_ORE_CLUSTER_BASE=243,
    ROCK_ORE_BOULDER_BASE=249, ROCK_ORE_COUNT=114
};
int qlcg_ore_boulder_model(unsigned kind0,unsigned count,unsigned element);
void qlcg_ore_boulder_center(unsigned count,unsigned element,float *x,float *z);
static inline int qlcg_ore_rock_index(int archetype) {
    int index=archetype-ROCK_ORE_ARCH_BASE;
    return (unsigned)index<ROCK_ORE_COUNT?index%ROCK_ORE_KINDS:-1;
}
static inline float qlcg_outcrop_instance_scale(int archetype,float size,double model_radius) {
    return qlcg_ore_rock_index(archetype)>=0 || qlcg_speleothem_index(archetype)>=0 ? size :
        qlcg_rock_instance_scale(size,model_radius);
}

int  qlcg_rock_material_init(void);
void qlcg_rock_material_shutdown(void);
int  qlcg_rock_material_count(void);

/* 取该岩石/形态/季节/区块几何；调用方不得释放 */
const RockGeometry *qlcg_rock_geometry(int index, int form, int season, int chunk);
float qlcg_rock_sprite_span(const RockGeometry *g);

const DecorationShape *qlcg_rock_collision_shape(int index, int form, int season, int chunk);

#endif
