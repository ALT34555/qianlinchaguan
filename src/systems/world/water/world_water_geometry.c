#include "world_water_claims.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/hydrology/hydrology_oxbow.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/surface/surface_sample.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include <math.h>

typedef struct {
    const RiverVectorPoint *points;
    SurfaceFrame frame;
    const RiverCurve *main;
    const SourceRiverNetwork *network;
    int count,source;
    double begin,end;
} WaterPath;

static bool water_path(const MacroWorld *w,int cell,int source,WaterPath *out) {
    if ((unsigned)cell>=(unsigned)w->cell_count) return false;
    if (source==QLCG_RIVER_STATION_MACRO) {
        RiverCurve *curve=qlcg_river_curve_at(w,cell);
        if (!curve || curve->count<2) return false;
        if (qlcg_is_river_head(w,cell) && !qlcg_river_ensure_profile(w,curve)) return false;
        *out=(WaterPath){.points=curve->points,.frame=curve->frame,.main=curve,.count=curve->count,
            .begin=isfinite(curve->outlet.arc)?curve->outlet.arc:0,
            .end=isfinite(curve->inlet.arc)?curve->inlet.arc:curve->points[curve->count-1].arc};
        return out->end>out->begin;
    }
    if (source<1 || source>SOURCE_RIVER_LIMIT) return false;
    const SourceRiverNetwork *n=qlcg_source_network(w,cell,1);
    for (int i=0;n && i<n->edge_count;i++) {
        const SourceRiverEdge *edge=n->edges+i;
        if (edge->source!=source-1 || edge->count<2) continue;
        *out=(WaterPath){.points=edge->points,.frame=n->frame,.network=n,.count=edge->count,
            .source=edge->source,.begin=edge->points[0].arc,.end=edge->points[edge->count-1].arc};
        return out->end>out->begin;
    }
    return false;
}

static const RiverVectorPoint *path_segment(const WaterPath *path,double arc) {
    int lo=0,hi=path->count-1;
    while (hi-lo>1) {
        int mid=lo+(hi-lo)/2;
        if (path->points[mid].arc<=arc) lo=mid;
        else hi=mid;
    }
    return path->points+lo;
}

static QlcgWaterSectionPoint cross_section(const WaterPath *path,int cell,double arc) {
    const RiverVectorPoint *a=path_segment(path,arc),*b=a+1;
    double t=qlcg_clampd((arc-a->arc)/fmax(1e-9,b->arc-a->arc),0,1);
    double x=qlcg_mixd(a->x,b->x,t),z=qlcg_mixd(a->z,b->z,t);
    double dx=b->x-a->x,dz=b->z-a->z,span=fmax(.001,hypot(dx,dz));
    double width=qlcg_mixd(a->width,b->width,t);
    if (path->main) width=qlcg_river_curve_head_width(path->main,arc,width);
    width=qlcg_source_receiver_width(path->network,path->main?0:1,path->main?cell:path->source,arc,width);
    SurfacePoint center=qlcg_frame_coordinates(&path->frame,x,z);
    SurfacePoint left=qlcg_frame_coordinates(&path->frame,x-dz/ span*width,z+dx/ span*width);
    SurfacePoint right=qlcg_frame_coordinates(&path->frame,x+dz/span*width,z-dx/span*width);
    return (QlcgWaterSectionPoint){center.x,center.z,left.x,left.z,right.x,right.z};
}

static bool river_piece(const WaterPath *path,int cell,int source,int piece,QlcgWaterTarget *target,
                        QlcgWaterSectionPoint out[QLCG_WATER_RIVER_POINTS]) {
    double first=path->begin+(double)piece*CHUNK_SIZE,last=fmin(first+CHUNK_SIZE,path->end);
    if (piece<0 || last<=first) return false;
    QlcgWaterSectionPoint middle=cross_section(path,cell,(first+last)*.5);
    uint32_t shape=0;
    for (int i=0;i<QLCG_WATER_RIVER_POINTS;i++) {
        if (!out && i!=0 && i!=QLCG_WATER_RIVER_POINTS/2 && i!=QLCG_WATER_RIVER_POINTS-1) continue;
        double arc=qlcg_mixd(first,last,(double)i/(QLCG_WATER_RIVER_POINTS-1));
        QlcgWaterSectionPoint p=cross_section(path,cell,arc);
        if (out) out[i]=p;
        if (i==0 || i==QLCG_WATER_RIVER_POINTS/2 || i==QLCG_WATER_RIVER_POINTS-1) {
            shape=qlcg_hash_u32(shape^(uint32_t)llround(p.x*2));
            shape=qlcg_hash_u32(shape^(uint32_t)llround(p.z*2));
        }
    }
    *target=(QlcgWaterTarget){.key={cell,source,0,piece,shape,WATER_KIND_RIVER},.x=middle.x,.z=middle.z};
    return true;
}

bool qlcg_water_local_river(const MacroWorld *w,int cell,int source,double arc,QlcgWaterTarget *target,
                            QlcgWaterSectionPoint out[QLCG_WATER_RIVER_POINTS]) {
    WaterPath path;
    if (!water_path(w,cell,source,&path)) return false;
    int last=(int)ceil((path.end-path.begin)/CHUNK_SIZE)-1;
    int piece=(int)floor((arc-path.begin)/CHUNK_SIZE);
    return river_piece(&path,cell,source,qlcg_clampi(piece,0,last),target,out);
}

bool qlcg_water_river_piece(const MacroWorld *w,const QlcgWaterKey *key,int offset,QlcgWaterTarget *target,
                            QlcgWaterSectionPoint out[QLCG_WATER_RIVER_POINTS]) {
    WaterPath path;
    return key->kind==WATER_KIND_RIVER && water_path(w,key->x,key->z,&path) &&
        river_piece(&path,key->x,key->z,key->piece+offset,target,out);
}

bool qlcg_water_target(const MacroWorld *w,double x,double z,QlcgWaterTarget *out) {
    if (!w || !out || !w->opt.artificial_enabled || !w->water || w->circumference<=0 ||
        !isfinite(x) || !isfinite(z)) return false;
    if (qlcg_world_flat(w)) {
        if (fabs(x)>w->circumference*.5 || fabs(z)>w->circumference*.5) return false;
    } else {
        if (fabs(z)>w->circumference*.25) return false;
        x=qlcg_world_wrap_x_d(w,x);
        (void)0;
    }
    int cx=(int)floor(x/CHUNK_SIZE),cz=(int)floor(z/CHUNK_SIZE);
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    QlcgOwnershipWater sample;
    if (w->height) sample=qlcg_surface_ownership_water(w,(float)x,(float)z);
    else {
        int cell=qlcg_world_cell_at_wxz(w,(float)x,(float)z);
        sample=(QlcgOwnershipWater){.kind=w->water[cell],.body=w->lake_id?w->lake_id[cell]+1:0};
    }
    if (sample.kind==WATER_KIND_DRY) return false;
    if ((sample.kind==WATER_KIND_RIVER || sample.kind==WATER_KIND_FALL) && sample.station.source)
        return qlcg_water_local_river(w,sample.station.cell,sample.station.source,sample.station.arc,out,NULL);
    int kind=sample.kind==WATER_KIND_RIVER || sample.kind==WATER_KIND_FALL?WATER_KIND_STATIC:sample.kind;
    *out=(QlcgWaterTarget){.key={.x=cx,.z=cz,.body=sample.body,.kind=(uint8_t)kind},.x=x,.z=z};
    return true;
}

static void frame_bounds(const SurfaceFrame *frame,double x,double z,double rx,double rz,double bounds[4]) {
    SurfacePoint center=qlcg_frame_coordinates(frame,x,z);
    bounds[0]=bounds[2]=center.x;
    bounds[1]=bounds[3]=center.z;
    for (int i=0;i<4;i++) {
        SurfacePoint p=qlcg_frame_coordinates(frame,x+(i&1?rx:-rx),z+(i&2?rz:-rz));
        if (!frame->flat) p.x=center.x+remainder(p.x-center.x,frame->C);
        bounds[0]=fmin(bounds[0],p.x); bounds[1]=fmin(bounds[1],p.z);
        bounds[2]=fmax(bounds[2],p.x); bounds[3]=fmax(bounds[3],p.z);
    }
}

bool qlcg_water_lake_bounds(const MacroWorld *w,int body,double bounds[4]) {
    if (body<QLCG_OXBOW_BODY) return qlcg_lake_body_bounds(w,body,bounds);
    if (body<QLCG_SOURCE_LAKE_BODY) {
        const OxbowPlan *p=qlcg_oxbow_plan(w,body-QLCG_OXBOW_BODY);
        if (!p) return false;
        frame_bounds(&p->frame,p->x,p->z,p->extent+32,p->extent+32,bounds);
        return true;
    }
    int id=body-QLCG_SOURCE_LAKE_BODY,cell=id/QLCG_SOURCE_BODIES,source=id%QLCG_SOURCE_BODIES;
    const SourceRiverNetwork *n=qlcg_source_network(w,cell,1);
    if (!n) return false;
    RiverSource pool;
    const RiverSource *s=NULL;
    if (source<n->source_count) s=n->sources+source;
    else if (source>=SOURCE_RIVER_LIMIT) for (int i=0;i<n->edge_count;i++) {
        const SourceRiverEdge *edge=n->edges+i;
        if (edge->target_kind!=SOURCE_TARGET_POOL || edge->source!=source-SOURCE_RIVER_LIMIT) continue;
        qlcg_source_terminal_pool(n,edge,&pool);
        s=&pool;
        break;
    }
    if (!s) return false;
    double radius=32+2*fmax(s->spring_radius,fmax(s->pool_rx,s->pool_rz));
    frame_bounds(&n->frame,s->x,s->z,radius,radius,bounds);
    return true;
}
