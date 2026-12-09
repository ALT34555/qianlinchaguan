#ifndef QLCG_WORLD_CAVES_INTERNAL_H
#define QLCG_WORLD_CAVES_INTERNAL_H

#include "world_caves.h"

bool qlcg_cave_river_site(const struct MacroWorld *w,float cx,float cz,float span,uint32_t seed,QlcgCave *out);
bool qlcg_cave_river_group(const struct MacroWorld *w,QlcgCave *river,float cx,float cz,float span,
                           uint32_t key,QlcgCave *out);
void qlcg_cave_landform(const struct MacroWorld *w,const QlcgCaveConfig *cfg,QlcgCave *c);
bool qlcg_cave_join_neighbor(const struct MacroWorld *w,QlcgCave *first,QlcgCave *second,uint32_t key);
float qlcg_cave_open_floor(const struct RegionData *chunk,float lx,float lz,float ground);
bool qlcg_cave_column_at_ground(const struct RegionData *chunk,float x,float z,float ground,
                               float feet,float body_h,float *floor,float *ceiling);
bool qlcg_cave_ore_geology(const struct MacroWorld *w, float x, float z,
                          float *ground, float *wetness, float *uplift);
float qlcg_cave_portal_light(float distance);
void qlcg_cave_add_skylight(const struct MacroWorld *w,QlcgCave *cave);
bool qlcg_cave_build_underground(const struct MacroWorld *w, const QlcgCaveConfig *cfg,
                                float x, float z, uint32_t seed, QlcgCave *out);

bool qlcg_cave_wet_site(const struct MacroWorld *w,float x,float z,float span,uint32_t seed,QlcgCave *out);
void qlcg_cave_pond(QlcgCave *c);
void qlcg_cave_bounds(QlcgCave *c);
void qlcg_cave_sample_grad(const struct MacroWorld *w, float wx, float wz, float eps,
                           float *out_h, float *out_wl, float *out_gx, float *out_gz);
bool qlcg_cave_build_through_tunnel(const struct MacroWorld *w, const QlcgCaveConfig *cfg,
                                    float cx, float cz, uint32_t seed, QlcgCave *out);
bool qlcg_cave_build_cliff_cave(const struct MacroWorld *w, const QlcgCaveConfig *cfg,
                                float cx, float cz, uint32_t seed, QlcgCave *out);
#endif
