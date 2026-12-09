#ifndef QLCG_HYDROLOGY_RIVER_INTERNAL_H
#define QLCG_HYDROLOGY_RIVER_INTERNAL_H
#include "hydrology_river.h"
#include "hydrology_profile.h"
#include "hydrology_junction.h"
#include "hydrology_waterfalls.h"
#include "hydrology_archive.h"
#include "core/math_util.h"

#define QLCG_RIVER_PI 3.14159265358979323846

typedef SurfacePoint Point;
typedef SurfaceFrame Frame;
typedef RiverVectorPoint CurvePoint;
typedef struct { int key; RiverDetailCandidates list; } RiverCellCache;
typedef struct { int key,valid,edges[3]; Frame frame; RiverJunction plan; } JunctionSlot;
typedef struct { const MacroWorld *w; const RiverCurve *c; } GroundContext;

static inline Point qlcg_river_cell_center(const MacroWorld *w,int i) {
    return (Point){((i%w->columns+.5)/w->columns-.5)*w->circumference,
                   ((i/w->columns+.5)/w->rows-.5)*qlcg_world_depth(w)};
}

static inline double qlcg_river_random_next(uint32_t *seed) {
    return qlcg_mulberry32_d(seed);
}

static inline double qlcg_river_curve_geometry_arc(const RiverCurve *c,double parameter) {
    if(c->edit_mode!=RIVER_CURVE_LOCAL_EDIT) return parameter;
    int lo=0,hi=c->count-1;
    while(hi-lo>1) { int mid=(lo+hi)/2; if(c->parameters[mid]>parameter) hi=mid; else lo=mid; }
    double t=qlcg_clampd((parameter-c->parameters[lo])/fmax(1e-9,c->parameters[hi]-c->parameters[lo]),0,1);
    return qlcg_mixd(c->points[lo].arc,c->points[hi].arc,t);
}

static inline Point qlcg_river_curve_position(const RiverCurve *c,double arc) {
    int lo=qlcg_river_curve_arc_end(c,arc);
    const CurvePoint *a=&c->points[lo?lo-1:0],*b=&c->points[lo];
    double span=b->arc-a->arc,t=span>0?qlcg_clampd((arc-a->arc)/span,0,1):0;
    return (Point){qlcg_mixd(a->x,b->x,t),qlcg_mixd(a->z,b->z,t)};
}

RiverCurve *qlcg_river_curve_build(const MacroWorld *w,int cell);
void qlcg_river_curve_free(RiverCurve *curve);
int qlcg_river_curve_finish(const MacroWorld *w,RiverCurve *curve,int restored);
double qlcg_river_width_limit(const MacroWorld *w,double wz);
int qlcg_river_curve_record(const MacroWorld *w,RiverCurve *curve,RiverBuffer *buffer);
int qlcg_river_curve_store(const MacroWorld *w,RiverCurve *curve);
RiverGround qlcg_river_curve_ground(void *context,double arc);
double qlcg_river_head_receiver_level(const MacroWorld *w,const RiverCurve *curve,double arc);
double qlcg_river_crossfall_level(const MacroWorld *w,RiverCurve *curve,Point point,Point direction,
                                 double arc,double radius,double offset,double natural,double level,
                                 double depth,double blend,double *grade);
RiverCellCache *qlcg_river_candidate_slot(const MacroWorld *w,int cell);
JunctionSlot *qlcg_river_junction_slot(const MacroWorld *w,int cell);
RiverCurve *qlcg_river_preview(const MacroWorld *w);
RiverCurve *qlcg_river_preview_swap(const MacroWorld *w,RiverCurve *preview);
const JunctionSlot *qlcg_river_junction_at(const MacroWorld *w,int cell);
int qlcg_river_junction_edge(const JunctionSlot *junction,int cell);
void qlcg_river_decorate_junction(const RiverJunction *plan,Point point,double weight,double core,RiverSurfaceSample *out);
#endif
