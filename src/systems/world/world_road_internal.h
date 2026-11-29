#ifndef QLCG_WORLD_ROAD_INTERNAL_H
#define QLCG_WORLD_ROAD_INTERNAL_H
#include "world_road.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool qlcg_road_reserve(void **items,int *capacity,int need,size_t stride);
RoadNetwork *qlcg_road_network(MacroWorld *w);
void qlcg_road_index_free(RoadNetwork *net);
void qlcg_road_connect(RoadNetwork *net,int edge);
int qlcg_road_portal(MacroWorld *w,RoadPoint p,int owner);
void qlcg_road_changed(MacroWorld *w,int edge);
bool qlcg_road_land_line(const MacroWorld *w,RoadPoint a,RoadPoint b,bool local);
int qlcg_road_find_node(const MacroWorld *w,RoadPoint p);
#endif
