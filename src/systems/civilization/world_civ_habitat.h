#ifndef QLCG_WORLD_CIV_HABITAT_H
#define QLCG_WORLD_CIV_HABITAT_H

#include "systems/world/planet_macro.h"
#include "systems/world/hydrology/hydrology_river.h"
#include <float.h>

typedef struct {
    float base,score;
    uint8_t weight, hint;
} QlcgCivRegion;

typedef struct {
    double x,z,radius;
    int kind;
} QlcgCivWaterPoint;

enum { CIV_SHORE_GRID=5, CIV_WATER_POINTS=64, CIV_RIVER_POINTS=161, CIV_WATER_RAYS=8 };

static inline double qlcg_civ_distance_bound(double distance) {
    return distance*distance*(1.+8.*DBL_EPSILON)+DBL_MIN;
}

typedef struct {
    int cell, count, path_count;
    const MacroWorld *world;
    bool has_lake_shore;
    QlcgCivWaterPoint points[CIV_WATER_POINTS];
    RiverMapPoint path[CIV_RIVER_POINTS];
    SurfaceFrame frame;
} QlcgCivWaters;

typedef struct QlcgCivRegions {
    int *cells[3], counts[3], capacity[3];
    int best_spawn;
    QlcgCivRegion *regions;
} QlcgCivRegions;

int qlcg_civ_tier(float score);
QlcgCivRegion qlcg_civ_region(const MacroWorld *w,int cell);
static inline QlcgCivRegion qlcg_civ_region_at(const MacroWorld *w,int cell,const QlcgCivRegions *index) {
    return index && index->regions ? index->regions[cell] : qlcg_civ_region(w,cell);
}
bool qlcg_civ_index_region(QlcgCivRegions *index,int cell,QlcgCivRegion region);
void qlcg_civ_regions_free(QlcgCivRegions *index);
void qlcg_civ_region_budget(MacroWorld *w,const int counts[3],bool home);
void qlcg_civ_water_rays(SurfacePoint rays[CIV_WATER_RAYS]);
void qlcg_civ_water_survey(const MacroWorld *w,int cell,QlcgCivRegion region,const SurfacePoint rays[CIV_WATER_RAYS],
                           QlcgCivWaters *waters);
QlcgCivSite qlcg_civ_score_site(const QlcgCivWaters *waters,const SurfacePoint rays[CIV_WATER_RAYS],
                               float base,double wx,double wz);
void qlcg_civ_place_groups(MacroWorld *w,const QlcgCivRegions *index);

#endif
