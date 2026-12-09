#ifndef QLCG_HYDROLOGY_RIVER_H
#define QLCG_HYDROLOGY_RIVER_H
#include "hydrology_types.h"
#include "hydrology_channel.h"
#include "hydrology_profile.h"
#include "hydrology_waterfalls.h"
#include "core/math_util.h"

enum { RIVER_CURVE_POINTS=161 };
enum { RIVER_CURVE_NATURAL, RIVER_CURVE_LOCAL_EDIT };

typedef struct { double left,right,top,bottom; } ReachBounds;
typedef struct {
    int cell,receiver,count,sea_mouth,profile_ready,profile_building,edit_mode,fixed_water;
    unsigned pin_count;
    unsigned long long used;
    SurfaceFrame frame;
    RiverVectorPoint points[RIVER_CURVE_POINTS];
    double parameters[RIVER_CURVE_POINTS],saved_curvature[RIVER_CURVE_POINTS];
    unsigned char edited_segments[RIVER_CURVE_POINTS];
    double depth_a,depth_b;
    double head_run,head_level,head_end;
    double detail_clear,detail_fade,valley_span,origin_x;
    ReachBounds detail_bounds;
    RiverProfile profile,ground_profile;
    MacroWaterfall waterfall;
    RiverVectorIndex spatial;
    RiverMouthPoint inlet,outlet;
} RiverCurve;

static inline double qlcg_river_main_width(const MacroWorld *w,int i) {
    return w->main_river_width?fmax(w->main_river_width[i],w->river_width[i]):w->river_width[i];
}

static inline int qlcg_river_curve_arc_end(const RiverCurve *c,double arc) {
    int lo=0,hi=c->count-1;
    while (lo<hi) { int mid=(lo+hi)/2; if (c->points[mid].arc<arc) lo=mid+1; else hi=mid; }
    return lo;
}

static inline double qlcg_river_curve_profile_arc(const RiverCurve *c,double arc) {
    if(c->edit_mode!=RIVER_CURVE_LOCAL_EDIT) return arc;
    int hi=qlcg_river_curve_arc_end(c,arc),lo=hi?hi-1:0;
    double t=qlcg_clampd((arc-c->points[lo].arc)/fmax(1e-9,c->points[hi].arc-c->points[lo].arc),0,1);
    return qlcg_mixd(c->parameters[lo],c->parameters[hi],t);
}

static inline double qlcg_river_curve_depth(const RiverCurve *c,double arc) {
    double length=c->edit_mode==RIVER_CURVE_LOCAL_EDIT?c->profile.arc:c->points[c->count-1].arc,t=length>0?qlcg_river_curve_profile_arc(c,arc)/length:0;
    return qlcg_mixd(c->depth_a,c->depth_b,t*t*(3-2*t));
}

static inline double qlcg_river_curve_level(const RiverCurve *c,double arc) {
    if(c->head_run>0&&arc<c->head_run)
        return qlcg_mixd(c->head_level,c->head_end,qlcg_smooth01d(arc/c->head_run));
    double parameter=qlcg_river_curve_profile_arc(c,arc),stored_level=qlcg_river_profile_level(&c->profile,parameter);
    if(c->fixed_water&&c->edit_mode==RIVER_CURVE_NATURAL)return stored_level;
    if(!c->ground_profile.count) return stored_level;
    double ground=qlcg_river_profile_level(&c->ground_profile,parameter);
    double depth=fmin(3,fmax(.6,qlcg_river_curve_depth(c,arc)*.5));
    return qlcg_clampd(stored_level,ground-depth,ground+.15);
}

static inline double qlcg_river_curve_head_width(const RiverCurve *c,double arc,double width) {
    return c->head_run>0?qlcg_mixd(fmin(2.8,width),width,qlcg_smooth01d(arc/c->head_run)):width;
}

RiverCurve *qlcg_river_curve_at(const MacroWorld *w,int cell);
int qlcg_river_ensure_profile(const MacroWorld *w,RiverCurve *curve);

/* 查询会更新缓存，同世界需串行 */
int qlcg_river_head_constraint(const MacroWorld *w,int cell,double *run,double *level);
void qlcg_river_surface(const MacroWorld *w, float wx, float wz, float natural,
                        RiverSurfaceSample *out);
void qlcg_river_surface_with_widths(const MacroWorld *w,float wx,float wz,float natural,
                                    const HydrologyWidthQuery *widths,RiverSurfaceSample *out);
int qlcg_river_join_station(const MacroWorld *w,int cell,double wx,double wz,double *arc);
int qlcg_river_path(const MacroWorld *w, int cell, RiverPathPoint *out, int capacity);
/* 地图路径复用既有河源约束 */
int qlcg_river_map_path(const MacroWorld *w, int cell, RiverMapPoint *out, int capacity);
int qlcg_river_mouth(const MacroWorld *w,int cell,int outlet,RiverMouthPoint *out);
void qlcg_river_surface_free(MacroWorld *w);
int qlcg_is_river_head(const MacroWorld *w,int cell);
double qlcg_river_discharge_width(double discharge);
int qlcg_macro_cell_has_water(const MacroWorld *w,int cell);
int qlcg_river_detail_candidates(const MacroWorld *w,int cell,RiverDetailCandidates *out);
int qlcg_river_edge_overlaps_segment(const MacroWorld *w,int edge_id,double ax,double az,double dx,double dz);
double qlcg_river_detail_gate(const MacroWorld *w,const RiverDetailCandidates *list,double wx,double wz,
                              RiverValleySample *valley);
double qlcg_river_relief_gate(const MacroWorld *w,const RiverDetailCandidates *list,double wx,double wz,double fade);
double qlcg_river_bank_field(uint32_t seed, int cell, double along, int side, double u);
int qlcg_river_bank_section(uint32_t seed, int cell, double along, double offset,
                            double radius, double depth, double level, double natural,
                            double curvature, double *height, int *wet);
int qlcg_river_bank_section_span(uint32_t seed,int cell,double along,double offset,
                                double radius,double depth,double level,double natural,
                                double curvature,double bank_span,double *height,int *wet);

#endif
