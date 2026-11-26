/* 初始聚落成簇选址 */
#include "world_civ_habitat.h"
#include "world_civ_placement.h"
#include "world_claims.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

enum { GROUP_TRIALS=8, WATER_CACHE=4 };
static const int inner_chunks[3]={250,94,32},outer_chunks[3]={625,250,94};

typedef struct {
    int center,size,tier;
} CivGroup;

typedef struct {
    QlcgCivWaters surveys[WATER_CACHE];
    int next_survey;
    uint32_t rng;
} GroupSearch;

typedef struct {
    int cell,cx,cz;
    QlcgCivSite site;
    float rank;
} FlagCandidate;

static unsigned next_int(GroupSearch *s) { return qlcg_hash_u32(++s->rng); }
static double unit(GroupSearch *s) { return (next_int(s)+.5)/4294967296.; }

static const QlcgCivWaters *survey(GroupSearch *s,const MacroWorld *w,const QlcgCivRegions *index,int cell) {
    for (int i=0;i<WATER_CACHE;i++) if (s->surveys[i].cell==cell) return s->surveys+i;
    QlcgCivWaters *out=s->surveys+s->next_survey;
    s->next_survey=(s->next_survey+1)%WATER_CACHE;
    qlcg_civ_water_survey(w,cell,index->regions[cell],out);
    return out;
}

static bool near_water(GroupSearch *s,const QlcgCivWaters *waters,double *x,double *z) {
    SurfacePoint p=qlcg_frame_local(&waters->frame,*x,*z);
    QlcgCivWaterPoint target={0};
    double best=INFINITY;
    if (waters->count && (waters->path_count<2 || next_int(s)%4!=0)) {
        for (int i=0;i<waters->count;i++) {
            const QlcgCivWaterPoint *point=waters->points+i;
            double d=hypot(p.x-point->x,p.z-point->z);
            if (d<best) {best=d;target=*point;}
        }
    } else {
        for (int i=0;i<waters->path_count;i++) {
            RiverMapPoint point=waters->path[i];
            double d=hypot(p.x-point.wx,p.z-point.wz);
            if (d<best) {best=d;target=(QlcgCivWaterPoint){point.wx,point.wz,point.half_width,CIV_WATER_RIVER};}
        }
    }
    if (!target.kind) return false;
    double angle=6.283185307179586*unit(s);
    double r=target.radius+CHUNK_SIZE*(2.+5.*unit(s));
    SurfacePoint at=qlcg_frame_coordinates(&waters->frame,target.x+r*cos(angle),target.z+r*sin(angle));
    *x=at.x;*z=at.z;
    return true;
}

static int weighted_tier(const QlcgCivRegions *index,double fraction) {
    double total=index->counts[0]+2.*index->counts[1]+4.*index->counts[2];
    double pos=fraction*total;
    if (pos<index->counts[0]) return 0;
    return pos<index->counts[0]+2.*index->counts[1]?1:2;
}

static int plan_groups(GroupSearch *s,const QlcgCivRegions *index,int goal,bool primitive,CivGroup *groups) {
    int single=primitive?goal/2+1:0;
    int n=0,roots=goal<3?goal:3,order[QLCG_CIV_INITIAL_MAX];
    static const int sizes[]={1,2,2,3,3,4};
    while (goal>0) {
        int size=primitive?(n<single?1:2+(int)(next_int(s)%2)):sizes[next_int(s)%6];
        int room=goal-(n<roots?roots-n-1:0);
        if (size>room) size=room;
        groups[n]=(CivGroup){.center=-1,.size=size};
        order[n]=n;
        int j=(int)(next_int(s)%(unsigned)(n+1));
        order[n]=order[j];order[j]=n;
        goal-=size;n++;
    }
    for (int i=0;i<n;i++)
        groups[order[i]].tier=weighted_tier(index,(i+unit(s))/n);
    return n;
}

static double chunk_distance(const MacroWorld *w,int cx,int cz,const TerritoryFaction *center) {
    int dx=abs(cx-center->cx);
    if (!qlcg_world_flat(w) && dx>w->equator_chunks/2) dx=w->equator_chunks-dx;
    return hypot(dx,cz-center->cz);
}

static int make_candidates(GroupSearch *s,MacroWorld *w,const QlcgCivRegions *index,
                           int cell,const TerritoryFaction *center,int tier,FlagCandidate out[GROUP_TRIALS]) {
    int n=0,side=w->opt.chunks_per_cell;
    for (int i=0;i<GROUP_TRIALS;i++) {
        double x,z;
        if (center) {
            double angle=6.283185307179586*unit(s);
            double r=inner_chunks[tier]+unit(s)*(outer_chunks[tier]-inner_chunks[tier]);
            x=center->wx+CHUNK_SIZE*r*cos(angle);
            z=center->wz+CHUNK_SIZE*r*sin(angle);
        } else {
            x=CHUNK_SIZE*((cell%w->columns-w->columns/2+unit(s))*side);
            z=CHUNK_SIZE*((cell/w->columns-w->rows/2+unit(s))*side);
        }
        int cx=(int)floor(x/CHUNK_SIZE),cz=(int)floor(z/CHUNK_SIZE);
        if (!qlcg_claims_canonical(w,&cx,cz)) continue;
        x=(cx+.5)*CHUNK_SIZE;z=(cz+.5)*CHUNK_SIZE;
        int here=qlcg_world_cell_at_wxz(w,(float)x,(float)z);
        if (!index->regions[here].weight) {w->civ_generation.rejected_water++;continue;}
        const QlcgCivWaters *waters=survey(s,w,index,here);
        if (i%2==0 && near_water(s,waters,&x,&z)) {
            cx=(int)floor(x/CHUNK_SIZE);cz=(int)floor(z/CHUNK_SIZE);
            if (!qlcg_claims_canonical(w,&cx,cz)) continue;
            x=(cx+.5)*CHUNK_SIZE;z=(cz+.5)*CHUNK_SIZE;
            if (qlcg_world_cell_at_wxz(w,(float)x,(float)z)!=here) continue;
        }
        if (center) {
            double d=chunk_distance(w,cx,cz,center);
            if (d<inner_chunks[tier] || d>outer_chunks[tier]) {w->civ_generation.rejected_spacing++;continue;}
        }
        QlcgCivSite site=qlcg_civ_score_site(waters,index->regions[here].base,x,z);
        float rank=site.score+(float)(4.*unit(s));
        int j=n++;
        while (j>0 && out[j-1].rank<rank) {out[j]=out[j-1];j--;}
        out[j]=(FlagCandidate){here,cx,cz,site,rank};
    }
    return n;
}

static int try_group_site(GroupSearch *s,MacroWorld *w,const QlcgCivRegions *index,CivGroup group,
                          int number,int anchor_gap) {
    const TerritoryFaction *center=group.center<0?NULL:w->factions+group.center;
    int tier=center?w->civ_sites[group.center].tier:group.tier;
    for (int pass=0;pass<30;pass++) {
        int cell=-1,gap=center?inner_chunks[tier]:anchor_gap;
        if (!center) {
            int table=pass<12?tier:weighted_tier(index,unit(s));
            if (!index->counts[table]) continue;
            cell=index->cells[table][next_int(s)%(unsigned)index->counts[table]];
            if (pass>=10) gap=pass<20?gap/4:0;
        }
        FlagCandidate candidates[GROUP_TRIALS];
        int n=make_candidates(s,w,index,cell,center,tier,candidates);
        for (int j=0;j<n;j++) {
            FlagCandidate *p=candidates+j;
            if (!qlcg_civ_try_site(w,p->cell,p->cx,p->cz,gap)) continue;
            int id=w->faction_count-1;
            p->site.group=(uint16_t)number;
            w->civ_sites[id]=p->site;
            return id;
        }
    }
    return -1;
}

static int place_batch(MacroWorld *w,const QlcgCivRegions *index,GroupSearch *search,
                       int goal,int group_offset,bool primitive) {
    int first=w->civ_generation.placed;
    CivGroup groups[QLCG_CIV_INITIAL_MAX];
    int n=plan_groups(search,index,goal,primitive,groups);
    bool legacy=w->opt.initial_civ_limit==QLCG_CIV_LEGACY_HABITAT;
    int last=group_offset,singles=0;
    for (int j=0;j<n;j++) {
        int gap=w->civ_generation.placed<QLCG_CIV_MIN_ROOTS?w->equator_chunks/8:0;
        int group=legacy?group_offset+j+1:last+1;
        groups[j].center=try_group_site(search,w,index,groups[j],group,gap);
        if (groups[j].center>=0) {last=group;singles++;w->civ_generation.groups++;}
    }
    for (int j=0;j<n;j++) {
        if (groups[j].center<0) continue;
        for (int k=1;k<groups[j].size;k++) {
            if (primitive && 2*(singles-(k==1))<=w->civ_generation.placed+1) break;
            int group=w->civ_sites[groups[j].center].group;
            if (try_group_site(search,w,index,groups[j],group,0)<0) break;
            if (k==1) singles--;
        }
    }
    int next=legacy?group_offset+n+1:last+1,misses=0;
    while (w->civ_generation.placed-first<goal) {
        CivGroup extra={.center=-1,.size=1,.tier=weighted_tier(index,unit(search))};
        int gap=w->civ_generation.placed<QLCG_CIV_MIN_ROOTS?w->equator_chunks/8:0;
        if (try_group_site(search,w,index,extra,next,gap)<0) {
            if (legacy || ++misses>=8) break;
            continue;
        }
        misses=0;next++;w->civ_generation.groups++;
    }
    return next-1;
}

void qlcg_civ_place_groups(MacroWorld *w,const QlcgCivRegions *index) {
    int first=w->faction_count;
    QlcgCivGeneration *g=&w->civ_generation;
    if (!g->budget || g->effective_cells<=0) return;
    GroupSearch search={.rng=w->opt.seed^0x68616232u};
    for (int k=0;k<WATER_CACHE;k++) search.surveys[k].cell=-1;
    int goal=g->budget,baseline=g->baseline_flags;
    bool calibrated=w->opt.initial_civ_limit<=QLCG_CIV_USE_HABITABILITY;
    bool extend=calibrated && qlcg_civ_progress(&w->opt)>5;
    int last=place_batch(w,index,&search,extend?baseline:goal,0,calibrated && w->opt.civ_degree==1);
    if (extend && g->placed) {
        g->baseline_flags=g->placed;
        int extra=(int)lround(g->placed*(qlcg_civ_progress(&w->opt)-5)/4);
        g->budget=g->placed+extra;
        if (extra) place_batch(w,index,&search,extra,last,false);
    }
    qlcg_civ_assign_eras(w,first);
}
