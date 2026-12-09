#ifndef QLCG_WORLD_ROUTE_TYPES_H
#define QLCG_WORLD_ROUTE_TYPES_H

/* 路网坐标与路腿轻量值类型 */
typedef struct { double x,z; } RoadPoint;
typedef struct { int edge; float start,end; } RoadLeg;

#endif
