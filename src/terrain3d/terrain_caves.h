#ifndef QLCG_TERRAIN_CAVES_H
#define QLCG_TERRAIN_CAVES_H

#include "terrain_types.h"
#include "../systems/world/planet_macro.h"
#include <stdbool.h>
#include <stdint.h>

/* 洞穴局部网格输出 */
typedef struct {
    TerrainVert *vertices;
    int count, capacity;
    int next_y;
    bool in_progress;
} TerrainCaveMesh;

bool qlcg_terrain_caves_step(TerrainCaveMesh *mesh,uint32_t *indices,int *count,bool *cut,
                            const RegionData *reg,const MacroWorld *w,const TerrainVert *tv,double ox,double oz);
bool qlcg_terrain_cave_visible(const RegionData *chunk,float x,float y,float z,bool underground);
void qlcg_terrain_caves_build(TerrainCaveMesh *mesh,
                              uint32_t *cutout_indices, int *cutout_count, bool *has_cutout,
                              const RegionData *reg, const MacroWorld *w,
                              const TerrainVert *surface_tv, double ox, double oz);

#endif
