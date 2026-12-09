/* 装饰云内部状态与网格辅助 */
#ifndef QLCG_PAINT_CLOUDS_INTERNAL_H
#define QLCG_PAINT_CLOUDS_INTERNAL_H

#include "paint_clouds.h"
#include "systems/world/climate/precip.h"

#define CLOUD_SIDE 33
#define CLOUD_WIND 129
#define CLOUD_NOISE 256

typedef struct { int x,z;bool ready;float cover,thickness; } CloudCell;
typedef struct {
    CloudCell cells[CLOUD_SIDE*CLOUD_SIDE];
    GLuint texture;
    int x,z;
} CloudGrid;
struct PaintClouds {
    CloudGrid grid[2];
    GLuint noise;
    const MacroWorld *world;
    const PrecipField *precip;
    uint32_t seed;
    int monsoon;
    bool wind_prograde,wind_ready;
    double time,tick,wall_tick,wind[CLOUD_WIND][2],velocity[CLOUD_WIND][2],target_vel[CLOUD_WIND][2];
    bool ready;
};

int qlcg_clouds_wrap(int x,int n);

#endif
