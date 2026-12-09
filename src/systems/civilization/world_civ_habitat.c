/* 宜居分档与候选水岸 */
#include "world_civ_habitat.h"
#include "world_civ_placement.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

int qlcg_civ_tier(float score) {
    return score>=90.f?2:score>=60.f?1:0;
}

static bool lake_wet(const MacroWorld *w,double x,double z) {
    LakeShoreField f=qlcg_lake_field(w,x,z);
    return f.lake && f.d<0 && f.bed<0;
}

static int macro_water_hint(const MacroWorld *w,int cell) {
    if (w->water[cell]==1) return -1;
    if (qlcg_lake_overlaps_cell(w,cell)) {
        float x,z;
        qlcg_world_cell_center(w,cell,&x,&z);
        double step=w->opt.chunks_per_cell*CHUNK_SIZE*.48;
        int wet=0;
        for (int dz=-1;dz<=1;dz++) for (int dx=-1;dx<=1;dx++)
            wet+=lake_wet(w,x+dx*step,z+dz*step);
        if (wet==9 || (w->water[cell]==2 && !w->lake_templates)) return -1;
        if (wet) return CIV_WATER_LAKE;
    }
    if (w->river_width[cell]>0 || w->main_river_width[cell]>0)
        return qlcg_is_river_head(w,cell)?CIV_WATER_SOURCE:CIV_WATER_RIVER;
    return CIV_WATER_NONE;
}

QlcgCivRegion qlcg_civ_region(const MacroWorld *w,int cell) {
    int hint=macro_water_hint(w,cell);
    if (hint<0) return (QlcgCivRegion){0};
    float base=qlcg_civ_climate_score(w,cell)-fmaxf(w->height[cell]-360.f,0)/40.f;
    int bonus=hint>=CIV_WATER_SOURCE?28:hint==CIV_WATER_RIVER?14:0;
    float score=base+bonus;
    return (QlcgCivRegion){base,score,(uint8_t)(1<<qlcg_civ_tier(score)),(uint8_t)hint};
}

bool qlcg_civ_index_region(QlcgCivRegions *index,int cell,QlcgCivRegion region) {
    index->regions[cell]=region;
    if (!region.weight) return true;
    int tier=region.weight/2,n=index->counts[tier];
    if (n==index->capacity[tier]) {
        int capacity=n?2*n:128;
        int *cells=realloc(index->cells[tier],(size_t)capacity*sizeof(*cells));
        if (!cells) return false;
        index->cells[tier]=cells;
        index->capacity[tier]=capacity;
    }
    index->cells[tier][n]=cell;
    index->counts[tier]++;
    return true;
}

void qlcg_civ_regions_free(QlcgCivRegions *index) {
    for (int i=0;i<3;i++) free(index->cells[i]);
    free(index->regions);
}

void qlcg_civ_region_budget(MacroWorld *w,const int counts[3],bool home) {
    QlcgCivGeneration *g=&w->civ_generation;
    for (int i=0;i<3;i++) g->region_counts[i]=counts[i];
    g->effective_cells=(counts[0]+2.*counts[1]+4.*counts[2])*.25;
    int side=w->opt.chunks_per_cell;
    g->land_chunks=(uint64_t)(counts[0]+counts[1]+counts[2])*side*side;
    int era=w->opt.civ_era;
    if (era<=QLCG_CIV_NONE || era>QLCG_CIV_ERA_UNLOCKED) return;
    const double reference_cells=11848.75;
    double area=(g->effective_cells/reference_cells)*(side/500.)*(side/500.);
    int base=(int)lround(246.63*pow(area,.21956));
    if (home && base<QLCG_CIV_MIN_ROOTS) base=QLCG_CIV_MIN_ROOTS;
    g->baseline_flags=base;
    double d=qlcg_civ_progress(&w->opt);
    g->budget=(int)lround(base*(d>=5?(d-1)/4:(d+1)/6));
    if (g->budget>QLCG_CIV_INITIAL_MAX) g->budget=QLCG_CIV_INITIAL_MAX;
    g->required_roots=home?QLCG_CIV_MIN_ROOTS:0;
    if (g->budget<g->required_roots) g->budget=g->required_roots;
}

static void lake_edge(const MacroWorld *w,QlcgCivWaters *waters,SurfacePoint a,SurfacePoint b,bool wet_a) {
    for (int k=0;k<12;k++) {
        SurfacePoint m={(a.x+b.x)*.5,(a.z+b.z)*.5};
        if (lake_wet(w,m.x,m.z)==wet_a) a=m; else b=m;
    }
    SurfacePoint p=qlcg_frame_local(&waters->frame,(a.x+b.x)*.5,(a.z+b.z)*.5);
    waters->points[waters->count++]=(QlcgCivWaterPoint){p.x,p.z,0,CIV_WATER_LAKE};
}

static void lake_edges(const MacroWorld *w,int cell,QlcgCivWaters *waters) {
    float x,z;
    qlcg_world_cell_center(w,cell,&x,&z);
    double span=w->opt.chunks_per_cell*CHUNK_SIZE-1.;
    double step=span/(CIV_SHORE_GRID-1);
    bool wet[CIV_SHORE_GRID][CIV_SHORE_GRID];
    for (int j=0;j<CIV_SHORE_GRID;j++) for (int i=0;i<CIV_SHORE_GRID;i++) {
        SurfacePoint p={x-span*.5+i*step,z-span*.5+j*step};
        bool inside=wet[j][i]=lake_wet(w,p.x,p.z);
        if (i && inside!=wet[j][i-1]) lake_edge(w,waters,p,(SurfacePoint){p.x-step,p.z},inside);
        if (j && inside!=wet[j-1][i]) lake_edge(w,waters,p,(SurfacePoint){p.x,p.z-step},inside);
    }
}

static bool pool_wet(const RiverSource *s,double x,double z) {
    double natural=s->pool_level+1.;
    RiverSurfaceSample hit={.kind=WATER_KIND_DRY,.height=(float)natural,.level=-1e9f};
    qlcg_source_basin(s,BASIN_SPRING,x,z,natural,&hit);
    return hit.kind==WATER_KIND_LAKE && hit.level>hit.height+.02f;
}

void qlcg_civ_water_rays(SurfacePoint rays[CIV_WATER_RAYS]) {
    for (int i=0;i<CIV_WATER_RAYS;i++) {
        double angle=i*.7853981633974483;
        rays[i]=(SurfacePoint){cos(angle),sin(angle)};
    }
}

static void pool_edges(QlcgCivWaters *waters,const RiverSource *s,const SurfacePoint rays[CIV_WATER_RAYS]) {
    if (!pool_wet(s,0,0)) return;
    double reach=fmax(8.,3.*fmax(s->pool_rx,s->pool_rz));
    for (int i=0;i<CIV_WATER_RAYS && waters->count<CIV_WATER_POINTS;i++) {
        double dx=rays[i].x,dz=rays[i].z,lo=0,hi=reach;
        if (pool_wet(s,dx*hi,dz*hi)) continue;
        for (int k=0;k<12;k++) {
            double mid=(lo+hi)*.5;
            if (pool_wet(s,dx*mid,dz*mid)) lo=mid; else hi=mid;
        }
        waters->points[waters->count++]=(QlcgCivWaterPoint){s->x+lo*dx,s->z+lo*dz,0,CIV_WATER_LAKE};
    }
}

void qlcg_civ_water_survey(const MacroWorld *w,int cell,QlcgCivRegion region,const SurfacePoint rays[CIV_WATER_RAYS],
                           QlcgCivWaters *waters) {
    waters->world=w;
    waters->cell=cell;
    waters->count=waters->path_count=0;
    waters->frame=qlcg_surface_frame(w,cell);
    waters->has_lake_shore=region.hint==CIV_WATER_LAKE || qlcg_lake_overlaps_cell(w,cell);
    if (waters->has_lake_shore) lake_edges(w,cell,waters);
    const SourceRiverNetwork *n=qlcg_source_network(w,cell,1);
    for (int k=0;n && k<n->source_count && waters->count<CIV_WATER_POINTS;k++) {
        const RiverSource *s=n->sources+k;
        if (s->planned<0 || s->planned==SOURCE_REGION_CHANNEL || s->damp_only || (!s->connected && !s->pool)) continue;
        if (s->planned==SOURCE_REGION_LAKE || (!s->connected && s->pool==3)) {
            pool_edges(waters,s,rays);
        } else {
            waters->points[waters->count++]=(QlcgCivWaterPoint){s->x,s->z,0,CIV_WATER_SOURCE};
        }
    }
    if (w->river_width[cell]<=0 && w->main_river_width[cell]<=0) return;
    waters->path_count=qlcg_river_map_path(w,cell,waters->path,CIV_RIVER_POINTS);
    for (int i=0;i<waters->path_count;i++) {
        RiverMapPoint *p=waters->path+i;
        SurfacePoint local=qlcg_frame_local(&waters->frame,p->wx,p->wz);
        p->wx=local.x;p->wz=local.z;
    }
}

static double lake_distance(const QlcgCivWaters *waters,const SurfacePoint rays[CIV_WATER_RAYS],
                            SurfacePoint at,double wx,double wz,double best) {
    if (!waters->has_lake_shore) return best;
    if (lake_wet(waters->world,wx,wz)) return 0;
    for (int i=0;i<CIV_WATER_RAYS;i++) {
        double dx=rays[i].x,dz=rays[i].z;
        double limit=fmin(32.*CHUNK_SIZE,best);
        for (double hi=fmin(limit,8.*CHUNK_SIZE);hi>0;hi=limit) {
            SurfacePoint probe=qlcg_frame_coordinates(&waters->frame,at.x+dx*hi,at.z+dz*hi);
            if (lake_wet(waters->world,probe.x,probe.z)) {
                double lo=0;
                for (int k=0;k<10;k++) {
                    double mid=(lo+hi)*.5;
                    probe=qlcg_frame_coordinates(&waters->frame,at.x+dx*mid,at.z+dz*mid);
                    if (lake_wet(waters->world,probe.x,probe.z)) hi=mid; else lo=mid;
                }
                best=hi;break;
            }
            if (hi>=limit) break;
        }
    }
    return best;
}

static void water_benefit(QlcgCivSite *site,float base,int kind,double metres) {
    double chunks=metres/CHUNK_SIZE;
    if (chunks>=32) return;
    float bonus=(float)((kind==CIV_WATER_RIVER?14:28)*fmax(0,fmin(1,fmin(chunks,(32.-chunks)/24.))));
    float score=base+bonus;
    if (score>site->score || (bonus>0 && score==site->score && metres<site->water_metres)) {
        site->score=score;site->water_metres=(float)metres;site->water_kind=(uint8_t)kind;
    }
}

QlcgCivSite qlcg_civ_score_site(const QlcgCivWaters *waters,const SurfacePoint rays[CIV_WATER_RAYS],
                               float base,double wx,double wz) {
    QlcgCivSite site={.score=base,.water_metres=-1};
    SurfacePoint at=qlcg_frame_local(&waters->frame,wx,wz);
    double nearest[4]={INFINITY,INFINITY,INFINITY,INFINITY};
    double bound[4]={INFINITY,INFINITY,INFINITY,INFINITY};
    for (int i=0;i<waters->count;i++) {
        const QlcgCivWaterPoint *p=waters->points+i;
        double dx=at.x-p->x,dz=at.z-p->z;
        if (dx*dx+dz*dz>bound[p->kind]) continue;
        double d=hypot(dx,dz);
        if (d<nearest[p->kind]) {nearest[p->kind]=d;bound[p->kind]=qlcg_civ_distance_bound(d);}
    }
    nearest[CIV_WATER_LAKE]=lake_distance(waters,rays,at,wx,wz,nearest[CIV_WATER_LAKE]);
    double bank=INFINITY;
    for (int i=1;i<waters->path_count;i++) {
        const RiverMapPoint *a=waters->path+i-1,*b=a+1;
        double dx=b->wx-a->wx,dz=b->wz-a->wz,len=dx*dx+dz*dz;
        double t=len>0?fmax(0,fmin(1,((at.x-a->wx)*dx+(at.z-a->wz)*dz)/len)):0;
        double width=a->half_width+t*(b->half_width-a->half_width);
        bank=fmin(bank,hypot(at.x-a->wx-t*dx,at.z-a->wz-t*dz)-width);
    }
    nearest[CIV_WATER_RIVER]=fmax(0,bank);
    for (int kind=CIV_WATER_RIVER;kind<=CIV_WATER_LAKE;kind++) water_benefit(&site,base,kind,nearest[kind]);
    site.tier=(uint8_t)qlcg_civ_tier(site.score);
    return site;
}
