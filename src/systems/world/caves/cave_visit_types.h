#ifndef QLCG_CAVE_VISIT_TYPES_H
#define QLCG_CAVE_VISIT_TYPES_H

#include <stdbool.h>
#include <stdint.h>

/* 洞穴访问与隧道捷径轻量值类型 */
enum { QLCG_CAVE_VISIT_POINTS=32 };
typedef struct { float x,y,z; } CavePoint;
typedef struct {
    uint32_t id;
    int cx,cz;
    uint8_t kind,portal;
    float length;
    bool road;
} QlcgTunnelShortcut;
typedef struct {
    uint32_t id;
    uint8_t kind,ore_mask,ore_kind,count,ore_segment;
    bool surface_start,surface_end;
    CavePoint ore_point;
    CavePoint points[QLCG_CAVE_VISIT_POINTS];
    float length;
} QlcgCaveVisit;

#endif
