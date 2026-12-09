#ifndef QLCG_CAVE_WATER_H
#define QLCG_CAVE_WATER_H
#include <stdio.h>
#include "systems/world/planet_macro.h"
#include "world_caves.h"
typedef struct { float level, flow_x, flow_z; bool curtain; } CaveWaterSample;
void qlcg_sample_water_reference(const MacroWorld *w,float x,float z,int season,SurfaceWater *out,IceSite *ice);
void qlcg_cave_water_changed(MacroWorld *w);
void qlcg_cave_water_tick(MacroWorld *w,double unix_ms);
void qlcg_cave_water_free(MacroWorld *w);
bool qlcg_cave_water_write(FILE *file,const MacroWorld *w);
bool qlcg_cave_water_read(FILE *file,long limit,MacroWorld *w);
typedef struct {float flow,stage;} CaveReachWater;
CaveReachWater qlcg_cave_reach_water(const MacroWorld *w,RiverStation station,float discharge);
CaveReachWater qlcg_cave_reach_water_at(const MacroWorld *w,RiverStation station,float discharge,float x,float z);
CaveReachWater qlcg_cave_reach_water_in_chunk(const RegionData *chunk,RiverStation station,float discharge);
float qlcg_cave_reach_fraction(const MacroWorld *w,RiverStation station,float discharge);
float qlcg_cave_water_baseline(const RegionData *chunk,float x,float y,float z);
CaveWaterSample qlcg_water_at_xyz(const RegionData *reg,float x,float y,float z);
float qlcg_cave_water_plane(const RegionData *chunk,float x,float y,float z);
float qlcg_cave_water_plane_in_air(const RegionData *chunk,float x,float y,float z);
int qlcg_cave_water_planes(const RegionData *chunk,float *levels,int capacity);
uint32_t qlcg_cave_water_revision(const MacroWorld *w);
uint32_t qlcg_cave_water_chunk_revision(const RegionData *chunk);
uint32_t qlcg_cave_water_topology(const MacroWorld *w);
void qlcg_cave_curtain_edge(const QlcgCave *c,float t,float *x,float *z);
float qlcg_cave_curtain_feed(const RegionData *chunk,const QlcgCave *c);
float qlcg_cave_river_surface(const QlcgCaveSegment *seg,float x,float z,float *level,float *floor);
int qlcg_cave_river_section(const QlcgCave *c,float x,float y,float z,float *level);
void qlcg_cave_river_edge(const QlcgCaveSegment *seg,float t,float *x,float *z,float *nx,float *nz);
float qlcg_cave_river_speed(const QlcgCaveSegment *seg,float feed);
float qlcg_cave_river_feed(const RegionData *chunk,const QlcgCave *c);
float qlcg_cave_river_fall_feed(const RegionData *chunk,const QlcgCave *c,int segment);
bool qlcg_cave_river_edited(const RegionData *chunk,const QlcgCave *c);
float qlcg_cave_river_wake(const RegionData *chunk,float x,float y,float z,float *flow_x,float *flow_z);
#endif
