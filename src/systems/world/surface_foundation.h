#ifndef QLCG_SURFACE_FOUNDATION_H
#define QLCG_SURFACE_FOUNDATION_H

#include "surface_internal.h"

enum { QLCG_FOUNDATION_MAX_BLEND = 4 * TERRAIN_GRID };

typedef struct {
    float x0,z0,x1,z1,blend,level;
} QlcgFoundation;

typedef struct {
    QlcgFoundation plots[9];
    int count;
} QlcgFoundations;

uint64_t qlcg_foundations_collect(const MacroWorld *w,float x,float z,bool whole_chunk,QlcgFoundations *out);
float qlcg_foundations_height(const QlcgFoundations *sites,float x,float z,float ground);
float qlcg_surface_before_foundations(const MacroWorld *w,float x,float z);
void qlcg_sample_surface_water_prepared(const MacroWorld *w,const QlcgFoundations *sites,float x,float z,int season,
    float *h,float *wl,float *temp,float *wet,float *desert,float *forest,float *aridity,float *uplift,
    SurfaceWater *water,IceSite *ice,QlcgNaturalSurfacePoint *ground);

#endif
