#include "hydrology_sources.h"
#include "hydrology_balance.h"
#include "hydrology_river.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/surface/surface_detail.h"
#include "systems/world/caves/world_caves.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MOUTH_SAMPLES = CAVE_OUTFLOW_SURVEY_M * 2 + 1, OUTLET_SITES = 27 };
typedef struct {
    CaveSourceOrigin origin;
    float dx, dz;
    int landing;
    float ground[MOUTH_SAMPLES];
} Mouth;
typedef struct { int ix,iz; } OutletSite;

static double supply(const MacroWorld *w,int cell) {
    return fmin(.12,qlcg_runoff_m3s(w->rainfall[cell],w->evaporation[cell],fmin(1,w->areas[cell])));
}

bool qlcg_cave_source_candidate(const MacroWorld *w,int cell) {
    if(!w->cave_geology || w->creator_regions || qlcg_cave_is_geology_survey(w) || !w->opt.cave_generation ||
       (unsigned)cell>=(unsigned)w->cell_count || !w->neighbors || !w->areas || !w->river_width ||
       !w->rainfall || !w->evaporation || (w->water[cell]!=0 && w->water[cell]!=3) ||
       w->river_width[cell]<=0 || w->height[cell]<12 || w->circumference/w->columns<640 ||
       (qlcg_hash_u32(w->opt.seed^((uint32_t)cell*0x9e3779b9u)^0x43535052u)&3u) ||
       supply(w,cell)<.006)return false;
    float low=w->height[cell],high=low;
    for(int k=0;k<8;k++) {
        float y=w->height[w->neighbors[cell*8+k]];
        low=fminf(low,y);high=fmaxf(high,y);
    }
    return high-low>=20;
}

static float ground_at(const MacroWorld *w,float x,float z) {
    float y;
    qlcg_cave_sample_ground(w,x,z,&y,NULL);
    return y;
}

static bool port_direction(const QlcgCave *c,int port,const QlcgCaveSegment **segment,float *dx,float *dz) {
    float x=c->portal_x[port],z=c->portal_z[port];
    for(int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        if(!(s->portal_mask&(1u<<port)) || s->fissure_axis)continue;
        float vx=s->bx-s->ax,vz=s->bz-s->az,len=hypotf(vx,vz);
        if(len<2 || fabsf(s->by-s->ay)>.5f*len)continue;
        float sign=hypotf(x-s->ax,z-s->az)<=hypotf(x-s->bx,z-s->bz)?-1.f:1.f;
        *segment=s;*dx=sign*vx/len;*dz=sign*vz/len;
        return true;
    }
    return false;
}

static float floor_at(const QlcgCave *c,const QlcgCaveSegment *s,float x,float z) {
    float dx=s->bx-s->ax,dz=s->bz-s->az;
    float t=qlcg_clampf(((x-s->ax)*dx+(z-s->az)*dz)/(dx*dx+dz*dz),0,1);
    float high=qlcg_lerpf(s->ay,s->by,t)+s->ry;
    for(int i=0;i<4 && qlcg_cave_shape_at(c,x,high,z)<=.035f;i++)high+=.5f;
    if(qlcg_cave_shape_at(c,x,high,z)<=.035f)return NAN;
    float low=high-.5f;
    for(int i=0;i<24 && qlcg_cave_shape_at(c,x,low,z)>0;i++)low-=.5f;
    if(qlcg_cave_shape_at(c,x,low,z)>0)return NAN;
    for(int i=0;i<8;i++) {
        float mid=(high+low)*.5f;
        if(qlcg_cave_shape_at(c,x,mid,z)>0)high=mid;else low=mid;
    }
    return high;
}

static bool hillside(const MacroWorld *w,const Mouth *m) {
    const CaveSourceOrigin *o=&m->origin;
    float low=o->by,high=o->by;
    for(int i=16;i<=64;i*=2) {
        high=fmaxf(high,ground_at(w,o->bx-i*m->dx,o->bz-i*m->dz));
        low=fminf(low,ground_at(w,o->bx+i*m->dx,o->bz+i*m->dz));
    }
    float relief=high-low;
    return relief>=12 && o->by>=low+.25f*relief && o->by<=high-.25f*relief;
}

static int outlet_form(Mouth *m) {
    float lip=m->origin.by;
    bool ledge=false;
    bool cliff=lip-m->ground[3]>1.55f;
    for(int i=2;i<MOUTH_SAMPLES;i++) {
        float drop=lip-m->ground[i];
        if(cliff && drop>=2.5f && i>=3 && i<=12 && m->ground[i-1]-m->ground[i]<.55f) {
            bool clear=true;
            for(int j=1;j<i-1;j++) {
                float t=(float)j/i;
                float y=lip-drop*t*t;
                if(y<m->ground[j]+.18f){clear=false;break;}
            }
            if(clear && m->ground[i/2]<lip-drop*.46f) {
                if(drop>10)return CAVE_OUTFLOW_NONE;
                m->landing=i;
                return CAVE_OUTFLOW_FALL;
            }
        }
        if(m->ground[i-2]-m->ground[i]>=.6f)ledge=true;
    }
    return ledge?CAVE_OUTFLOW_STEP:CAVE_OUTFLOW_STREAM;
}

static bool outflow(const MacroWorld *w,const QlcgCave *c,int port,Mouth *m) {
    const QlcgCaveSegment *seg;
    if(!port_direction(c,port,&seg,&m->dx,&m->dz))return false;
    CaveSourceOrigin *o=&m->origin;
    float px=c->portal_x[port],pz=c->portal_z[port];
    o->depth=.24f;
    o->half_width=fminf(1.35f,seg->rx*.40f);
    if(o->half_width<.5f)return false;
    for(int i=-10;i<=16;i++) {
        float x=px+.5f*i*m->dx,z=pz+.5f*i*m->dz;
        float floor=floor_at(c,seg,x,z);
        if(!isfinite(floor) || ground_at(w,x,z)>floor+o->depth)continue;
        o->bx=x;o->by=floor;o->bz=z;
        o->ax=x-4*m->dx;o->az=z-4*m->dz;
        o->ay=floor_at(c,seg,o->ax,o->az);
        if(isfinite(o->ay))break;
    }
    if(!isfinite(o->ay) || !hillside(w,m) || fabsf(o->ay-o->by)>.95f ||
       ground_at(w,o->ax,o->az)<o->ay+.8f || qlcg_cave_portal_reserved(w,o->bx,o->bz))return false;
    o->head=fminf(o->by+2.0f,o->ay+seg->ry*.62f);
    if(o->head<o->by+.52f)return false;
    for(int i=0;i<5;i++) {
        float t=i*.2f,x=qlcg_lerpf(o->ax,o->bx,t),z=qlcg_lerpf(o->az,o->bz,t);
        float y=qlcg_lerpf(fmaxf(o->ay,o->by),o->by,t)+o->depth;
        if(qlcg_cave_shape_at(c,x,y,z)<.025f || qlcg_cave_shape_at(c,x,y+1.2f,z)<.025f)
            return false;
    }
    if(c->portal_count==2 && c->portal_y[1-port]<o->head)return false;
    m->ground[0]=o->by;
    for(int i=1;i<MOUTH_SAMPLES;i++) {
        float x=o->bx+.5f*i*m->dx,z=o->bz+.5f*i*m->dz,water;
        qlcg_cave_sample_ground(w,x,z,m->ground+i,&water);
        if(!isfinite(m->ground[i]) || m->ground[i]>m->ground[i-1]+.32f || water>m->ground[i]+.02f)return false;
    }
    o->portal=port;
    o->form=outlet_form(m);
    return o->form!=CAVE_OUTFLOW_NONE;
}

static bool edge_clear(const SourceRiverNetwork *n,const RiverVectorPoint *p,int count) {
    for(int i=0;i<count;i++) {
        for(int j=0;j<n->edge_count;j++) {
            const SourceRiverEdge *e=n->edges+j;
            double d,t;
            int near=qlcg_river_index_nearest(&e->spatial,e->points,p[i].x,p[i].z,&d,&t);
            if(near>=0 && d<p[i].width+fmax(e->points[near].width,e->points[near+1].width)+2)return false;
        }
    }
    return true;
}

static int mouth_path(const MacroWorld *w,const SurfaceFrame *frame,int cell,Mouth *m,
                     RiverVectorPoint *p,const RiverVectorPoint *tail) {
    CaveSourceOrigin *o=&m->origin;
    int count=0;
    double level=o->by+o->depth;
    for(int i=0;i<MOUTH_SAMPLES-1;i++) {
        if(m->landing && i && i<m->landing)continue;
        double x=o->bx+.5*i*m->dx,z=o->bz+.5*i*m->dz;
        SurfacePoint f=qlcg_frame_local(frame,x,z);
        if(qlcg_world_cell_at_wxz(w,(float)x,(float)z)!=cell)return 0;
        double arc=count?p[count-1].arc+hypot(f.x-p[count-1].x,f.z-p[count-1].z):0;
        level=fmin(level,m->ground[i]+o->depth);
        double spread=qlcg_smooth01d((i-4.)/(MOUTH_SAMPLES-5.));
        p[count++]=(RiverVectorPoint){.wx=x,.wz=z,.x=f.x,.z=f.z,.arc=arc,.level=level,
            .width=qlcg_mixd(o->half_width,tail->width,spread),
            .depth=qlcg_mixd(o->depth,tail->depth,spread)};
    }
    o->finish=(float)(p[count-1].arc+hypot(tail->x-p[count-1].x,tail->z-p[count-1].z));
    return count;
}

static int route(const MacroWorld *w,SourceRiverNetwork *n,const RiverPathPoint *main,int main_count,
                 Mouth *m,RiverSource *source,SourceRiverEdge *edge) {
    CaveSourceOrigin *o=&m->origin;
    if(qlcg_world_cell_at_wxz(w,o->bx,o->bz)!=n->cell)return 0;
    const SurfaceFrame *frame=&n->frame;
    SurfacePoint start=qlcg_frame_local(frame,o->bx,o->bz);
    SurfacePoint tail=qlcg_frame_local(frame,o->bx+CAVE_OUTFLOW_SURVEY_M*m->dx,o->bz+CAVE_OUTFLOW_SURVEY_M*m->dz);
    double dx=tail.x-start.x,dz=tail.z-start.z,reach=hypot(dx,dz);
    if(reach<1)return 0;
    dx/=reach;dz/=reach;
    const int cell=n->cell;
    uint32_t seed=qlcg_hash_u32(o->cave_id^w->opt.seed);
    *source=(RiverSource){.seed=seed,.connected=1,.direction_x=dx,.direction_z=dz};
    qlcg_source_dimensions(w->rainfall[cell],w->evaporation[cell],w->columns,0,source);
    source->discharge=supply(w,cell);
    source->half_width=fmin(3.0,fmax(1.4,source->half_width));
    source->min_half_width=.50;source->depth=fmin(.52,source->depth);
    source->damp_only=1;
    qlcg_source_form_choose(w,n,source,n->source_count);
    double start_level=o->by+o->depth;
    for(int i=1;i<MOUTH_SAMPLES;i++)start_level=fmin(start_level,m->ground[i]+o->depth);
    double limit=fmin(2600,w->circumference/w->columns*.46);
    double best[3]={INFINITY,INFINITY,INFINITY};int picks[3]={-1,-1,-1};
    for(int i=0;i<main_count;i++) {
        SurfacePoint p=qlcg_frame_local(frame,main[i].wx,main[i].wz);
        double x=p.x-tail.x,z=p.z-tail.z,d=hypot(x,z);
        if(d<68 || d>limit || x*dx+z*dz<.32*d || main[i].level>=start_level-.5)continue;
        for(int j=0;j<3;j++)if(d<best[j]) {
            for(int k=2;k>j;k--){best[k]=best[k-1];picks[k]=picks[k-1];}
            best[j]=d;picks[j]=i;break;
        }
    }
    if(picks[0]<0)return 0;
    RiverVectorPoint *p=calloc(HYDROLOGY_PATH_POINTS,sizeof(*p));
    if(!p)return -1;
    for(int j=0;j<3 && picks[j]>=0;j++) {
        int at=picks[j];
        RiverVectorPoint *q=p+MOUTH_SAMPLES;
        SurfacePoint target=qlcg_frame_local(frame,main[at].wx,main[at].wz);
        int count=qlcg_source_template(tail.x,tail.z,target.x,target.z,seed,j,q);
        if(count<2 || count>HYDROLOGY_PATH_POINTS-MOUTH_SAMPLES)continue;
        q[count-1].level=main[at].level;
        source->level=start_level;
        count=qlcg_source_profile(w,frame,cell,source,q,count,0,main[at].half_width,&edge->profile);
        if(count<2)continue;
        bool valid=true;
        for(int k=0;k<count;k++) {
            if(qlcg_world_cell_at_wxz(w,(float)q[k].wx,(float)q[k].wz)!=cell ||
               q[k].level<ground_at(w,(float)q[k].wx,(float)q[k].wz)-8.0){valid=false;break;}
        }
        if(!valid || !edge_clear(n,q,count))continue;
        int prefix=mouth_path(w,frame,cell,m,p,q);
        if(!prefix || !edge_clear(n,p,prefix))continue;
        double arc=o->finish;
        memmove(p+prefix,q,(size_t)count*sizeof(*p));
        for(int k=prefix;k<prefix+count;k++)p[k].arc+=arc;
        count+=prefix;
        qlcg_source_profile_finish(&edge->profile,p,count,qlcg_source_form(source->spring_form)->drops,0);
        for(int k=0;k<prefix;k++)p[k].fall=(o->form==CAVE_OUTFLOW_FALL && !k) ||
            (o->form==CAVE_OUTFLOW_STEP && p[k].level-p[k+1].level>.22);
        if(!qlcg_river_index_build(&edge->spatial,p,count,edge->profile.influence)) {
            free(p);return -1;
        }
        source->x=start.x;source->z=start.z;source->level=source->surface_level=p[0].level;
        source->cave=*o;
        edge->points=p;edge->count=count;edge->source=n->source_count;edge->target=cell;
        const RiverVectorPoint *end=p+count-1;
        double len=hypot(end->x-p[count-2].x,end->z-p[count-2].z);
        qlcg_junction_configure(&edge->join,seed,(end->x-p[count-2].x)/fmax(.01,len),(end->z-p[count-2].z)/fmax(.01,len));
        edge->join_x=end->x;edge->join_z=end->z;edge->join.radius=fmax(16,end->width*6);
        return 1;
    }
    free(p);
    return 0;
}

static int collect_sites(const MacroWorld *w,const MacroCellPlan *plan,const SurfaceFrame *frame,const RiverPathPoint *main,
                         int count,OutletSite out[OUTLET_SITES]) {
    int total=0,wrap;
    double span=qlcg_cave_lattice_width(w,&wrap);
    static const int offsets[9][2]={{0,0},{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,-1},{-1,1},{1,1}};
    for(int side=-1;side<=1;side++) {
        SurfacePoint center=qlcg_frame_coordinates(frame,plan->source.x,plan->source.z);
        float best=-INFINITY;
        for(int j=1;side && j<=5;j++) {
            int k=1+(count-3)*j/6;
            SurfacePoint a=qlcg_frame_local(frame,main[k-1].wx,main[k-1].wz);
            SurfacePoint b=qlcg_frame_local(frame,main[k+1].wx,main[k+1].wz);
            SurfacePoint p=qlcg_frame_local(frame,main[k].wx,main[k].wz);
            double len=hypot(b.x-a.x,b.z-a.z);
            if(len<1)continue;
            double dx=side*(b.z-a.z)/len,dz=side*(a.x-b.x)/len;
            SurfacePoint lo=qlcg_frame_coordinates(frame,p.x+70*dx,p.z+70*dz);
            SurfacePoint mid=qlcg_frame_coordinates(frame,p.x+225*dx,p.z+225*dz);
            SurfacePoint hi=qlcg_frame_coordinates(frame,p.x+370*dx,p.z+370*dz);
            float near=ground_at(w,(float)lo.x,(float)lo.z),h=ground_at(w,(float)mid.x,(float)mid.z);
            float upper=ground_at(w,(float)hi.x,(float)hi.z);
            float score=fminf(h-near,upper-h)+.12f*(h-(float)main[k].level);
            if(score>best){best=score;center=mid;}
        }
        if(side && !(best>=.65f))continue;
        int ix=(int)floor((center.x+(wrap?w->circumference*.5:0))/span);
        int iz=(int)floor(center.z/CAVE_LATTICE_M);
        for(int i=0;i<9;i++) {
            int cx=ix+offsets[i][0],cz=iz+offsets[i][1];
            if(wrap)cx=(cx%wrap+wrap)%wrap;
            bool duplicate=false;
            for(int k=0;k<total;k++)if(out[k].ix==cx && out[k].iz==cz){duplicate=true;break;}
            if(!duplicate)out[total++]=(OutletSite){cx,cz};
        }
    }
    return total;
}

bool qlcg_cave_source_plan(const MacroWorld *w,SourceRiverNetwork *n) {
    if(n->source_count>=SOURCE_RIVER_LIMIT || n->edge_count>=SOURCE_RIVER_LIMIT || n->geometry_ready)return true;
    const MacroWorld *survey=qlcg_cave_geology_view(w);
    if(!survey)return false;
    const MacroCellPlan *plan=qlcg_macro_cell_plan(survey,n->cell);
    if(!plan || !plan->source.valid || plan->head)return true;
    RiverPathPoint main[161];int count=qlcg_river_path(survey,n->cell,main,161);
    if(count<2)return true;
    OutletSite sites[OUTLET_SITES];
    int sites_count=collect_sites(survey,plan,&n->frame,main,count,sites);
    for(int create=0;create<2;create++)for(int i=0;i<sites_count;i++) {
        int cx=sites[i].ix,cz=sites[i].iz;
        QlcgCave cave;
        if(!qlcg_cave_source_site(w,cx,cz,n->cell,create!=0,&cave) ||
           cave.kind>=CAVE_KIND_HAND_EDIT || cave.kind==CAVE_KIND_CIV_TUNNEL ||
           cave.landform==CAVE_FORM_RIVER || cave.joint_id || cave.shelter ||
           cave.seg_count>=QLCG_CAVE_MAX_SEGS)continue;
        for(int p=0;p<cave.portal_count;p++) {
            Mouth m={.origin={.ix=cx,.iz=cz,.cave_id=cave.id,.generated=create},.landing=0};
            m.origin.ay=NAN;
            if(!outflow(survey,&cave,p,&m))continue;
            RiverSource source;
            SourceRiverEdge edge={0};
            int result=route(survey,n,main,count,&m,&source,&edge);
            if(result<0)return false;
            if(!result)continue;
            n->sources[n->source_count++]=source;
            n->edges[n->edge_count++]=edge;
            return true;
        }
    }
    return true;
}
