#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "cave_water.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"

typedef struct { float x,y,z; } RiverCavePoint;
typedef struct {
    RiverCavePoint p;
    SurfaceWater wet;
} RiverCaveMouth;

static float wrap_near(const MacroWorld *w,float x,float around) {
    return qlcg_world_wrap_near_f(w,x,around);
}

static int path_arc_end(const RiverVectorPoint *p,int count,double arc) {
    int lo=1,hi=count-1;
    while(lo<hi) {
        int mid=(lo+hi)/2;
        if(p[mid].arc<arc)lo=mid+1;else hi=mid;
    }
    return lo;
}

static RiverCavePoint arc_point(const MacroWorld *w,const RiverVectorPoint *p,int count,double arc,float cx) {
    int k=path_arc_end(p,count,arc);
    const RiverVectorPoint *a=p+k-1,*b=a+1;
    double t=qlcg_clampd((arc-a->arc)/fmax(.001,b->arc-a->arc),0,1);
    float ax=wrap_near(w,(float)a->wx,cx),bx=wrap_near(w,(float)b->wx,ax);
    return (RiverCavePoint){qlcg_lerpf(ax,bx,(float)t),0,(float)qlcg_mixd(a->wz,b->wz,t)};
}

static bool own_point(RiverCavePoint p,float cx,float cz,float span) {
    return fabsf(p.x-cx)<span*.5f-2 && fabsf(p.z-cz)<78;
}

static bool river_mouth(const MacroWorld *w,int cell,int source,RiverCavePoint p,RiverCaveMouth *out) {
    SurfaceWater sw;
    qlcg_sample_water_reference(w,p.x,p.z,0,&sw,NULL);
    if((sw.kind!=WATER_KIND_RIVER && sw.kind!=WATER_KIND_FALL) || sw.station.cell!=cell || sw.station.source!=source ||
       sw.depth<.34f || sw.discharge<=0 || qlcg_cave_portal_reserved(w,p.x,p.z))return false;
    p.y=sw.bed;
    *out=(RiverCaveMouth){p,sw};
    return true;
}

static bool sea_mouth(const MacroWorld *w,RiverCavePoint p,RiverCaveMouth *out) {
    SurfaceWater sw;
    qlcg_sample_water_reference(w,p.x,p.z,0,&sw,NULL);
    if(sw.kind!=WATER_KIND_SEA || sw.depth<.34f || sw.depth>1.75f ||
       qlcg_cave_portal_reserved(w,p.x,p.z))return false;
    p.y=sw.bed;
    *out=(RiverCaveMouth){p,sw};
    return true;
}

static RiverCavePoint route_point(RiverCavePoint a,RiverCavePoint b,float nx,float nz,
                                     float t,float lateral,float y) {
    return (RiverCavePoint){qlcg_lerpf(a.x,b.x,t)+nx*lateral,y,qlcg_lerpf(a.z,b.z,t)+nz*lateral};
}

static bool shore_step(const MacroWorld *w,const RiverCaveMouth *outlet,float nx,float nz,RiverCavePoint *step) {
    RiverCavePoint p=outlet->p;
    bool coast=outlet->wet.kind==WATER_KIND_SEA;
    int limit=coast?13:9;
    for(int r=3;r<=limit;r+=2) {
        for(int j=0;j<(coast?3:1);j++) {
            static const float skew[]={0,.48f,-.48f};
            float x=p.x+(nx-nz*skew[j])*r,z=p.z+(nz+nx*skew[j])*r;
            SurfaceWater sw;
            qlcg_sample_water_reference(w,x,z,0,&sw,NULL);
            if(sw.depth>.035f || sw.bed<outlet->wet.level+.15f || sw.bed>outlet->wet.level+4.8f ||
               qlcg_cave_portal_reserved(w,x,z))continue;
            *step=(RiverCavePoint){x,sw.bed-.23f,z};
            return true;
        }
    }
    return false;
}

static void add_passage(QlcgCave *c,RiverCavePoint a,RiverCavePoint b,float width,float height,
                        uint8_t feature,uint8_t portal) {
    float da=fminf(hypotf(a.x-c->portal_x[0],a.z-c->portal_z[0]),hypotf(a.x-c->portal_x[1],a.z-c->portal_z[1]));
    float db=fminf(hypotf(b.x-c->portal_x[0],b.z-c->portal_z[0]),hypotf(b.x-c->portal_x[1],b.z-c->portal_z[1]));
    c->segs[c->seg_count++]=(QlcgCaveSegment){
        .ax=a.x,.ay=a.y,.az=a.z,.bx=b.x,.by=b.y,.bz=b.z,.rx=width,.ry=height*.5f,
        .floor_flat=.8f,.noise_amp=.14f,.sky_a=qlcg_cave_portal_light(da),
        .sky_b=qlcg_cave_portal_light(db),.feature=feature,.portal_mask=portal
    };
}

static void add_channel(QlcgCave *c,RiverCavePoint a,RiverCavePoint b,float width,float height,
                        float level_a,float level_b,float water_width,uint8_t form,uint8_t portal) {
    add_passage(c,a,b,width,height,CAVE_SEG_CHANNEL,portal);
    QlcgCaveSegment *s=&c->segs[c->seg_count-1];
    s->water_a=level_a;
    s->water_b=level_b;
    s->water_half_width=water_width;
    s->water_kind=form;
}

static bool behind_portal(const QlcgCave *c,float x,float z) {
    for(int i=0;i<c->portal_count;i++) {
        if(hypotf(x-c->portal_x[i],z-c->portal_z[i])<c->portal_r[i])return false;
    }
    return true;
}

static bool buried_passages(const MacroWorld *w,const QlcgCave *c) {
    float cover=c->secondary_form==CAVE_FORM_SEA_WINDOW?.52f:.72f;
    for(int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        float dx=s->bx-s->ax,dz=s->bz-s->az,length=hypotf(dx,dz);
        if(length<.5f)return false;
        int count=(int)ceilf(length/5);
        float nx=-dz/length,nz=dx/length;
        for(int j=0;j<=count;j++) {
            float t=(float)j/count,x=s->ax+t*dx,z=s->az+t*dz;
            float roof=qlcg_lerpf(s->ay,s->by,t)+2*s->ry;
            for(int k=-1;k<=1;k++) {
                float offset=k*s->rx*.67f,px=x+offset*nx,pz=z+offset*nz,ground;
                if(!behind_portal(c,px,pz))continue;
                qlcg_cave_sample_ground(w,px,pz,&ground,NULL);
                if(ground<roof+(k?-.32f:cover))return false;
            }
        }
    }
    return true;
}

static bool bed_contact(const MacroWorld *w,const QlcgCave *c,const RiverCaveMouth *mouth) {
    RiverCavePoint p=mouth->p;
    if(qlcg_cave_shape_at(c,p.x,p.y-.05f,p.z)<.12f)return false;
    for(int z=-1;z<=1;z++)for(int x=-1;x<=1;x++) {
        float px=roundf(p.x)+x,pz=roundf(p.z)+z;
        SurfaceWater wet;
        qlcg_sample_water_reference(w,px,pz,0,&wet,NULL);
        bool river=mouth->wet.kind==WATER_KIND_RIVER || mouth->wet.kind==WATER_KIND_FALL;
        bool connected=wet.kind==mouth->wet.kind || (river && (wet.kind==WATER_KIND_RIVER || wet.kind==WATER_KIND_FALL));
        if(!connected || wet.depth<.15f || wet.station.cell!=mouth->wet.station.cell ||
           wet.station.source!=mouth->wet.station.source)continue;
        float y=floorf(wet.bed);
        if(qlcg_cave_shape_at(c,px,y,pz)>.09f && qlcg_cave_shape_at(c,px,wet.bed-.05f,pz)>.09f)return true;
    }
    return false;
}

static QlcgCaveRiverPort port(const RiverCaveMouth *m) {
    return (QlcgCaveRiverPort){.cell=m->wet.station.cell,.source=m->wet.station.source,.arc=m->wet.station.arc,
        .level=m->wet.level,.bed=m->wet.bed,.kind=m->wet.kind};
}

static bool supported_bank(const QlcgCave *c) {
    for(int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        if(s->feature!=CAVE_SEG_BANK && s->feature!=CAVE_SEG_WALK)continue;
        bool approach=s->feature==CAVE_SEG_WALK && c->secondary_form==CAVE_FORM_SEA_WINDOW;
        for(int k=0;k<=6;k++) {
            float t=k/6.f,x=qlcg_lerpf(s->ax,s->bx,t),y=qlcg_lerpf(s->ay,s->by,t),z=qlcg_lerpf(s->az,s->bz,t);
            if(qlcg_cave_shape_at(c,x,y+1.67f,z)<.17f || (!approach && qlcg_cave_shape_at(c,x,y-.62f,z)>.11f))return false;
        }
    }
    return true;
}

static bool sealed_channel(const QlcgCave *c,const QlcgCaveSegment *s,bool swim) {
    float dx=s->bx-s->ax,dz=s->bz-s->az,run=hypotf(dx,dz);
    for(int i=3;i<=7;i++) {
        float t=i*.1f,x=s->ax+t*dx,y=qlcg_lerpf(s->ay,s->by,t),z=s->az+t*dz;
        bool sealed=true;
        for(int j=-3;j<=3;j++) {
            float offset=j*.55f,px=x-dz/run*offset,pz=z+dx/run*offset;
            if(qlcg_cave_shape_at(c,px,s->water_a,pz)>-.04f)sealed=false;
        }
        if(sealed && (qlcg_cave_shape_at(c,x,y+1.93f,z)>.10f)==swim)return true;
    }
    return false;
}

static RiverCavePoint cross_point(RiverCavePoint a,RiverCavePoint b,float t) {
    return (RiverCavePoint){qlcg_lerpf(a.x,b.x,t),qlcg_lerpf(a.y,b.y,t),qlcg_lerpf(a.z,b.z,t)};
}

static bool swim_clearance(const QlcgCave *c,RiverCavePoint a,RiverCavePoint b) {
    static const float offsets[]={.45f,.85f,1.60f,1.70f};
    static const float radii[]={.225f,.30f,.30f,.09f};
    float run=hypotf(a.x-b.x,a.z-b.z);
    int steps=(int)ceilf(run*2);
    if(steps<1)return false;
    for(int k=0;k<=steps;k++) {
        RiverCavePoint p=cross_point(a,b,(float)k/steps);
        for(int i=0;i<4;i++) {
            if(qlcg_cave_shape_at(c,p.x,p.y+.27f+offsets[i],p.z)<radii[i])return false;
        }
    }
    return true;
}

static bool swim_ramp(const QlcgCave *c,RiverCavePoint foot,RiverCavePoint land,float water) {
    float run=hypotf(land.x-foot.x,land.z-foot.z);
    return land.y>water+.035f && land.y-foot.y<run*.55f &&
        qlcg_cave_shape_at(c,land.x,land.y-.52f,land.z)<.06f && swim_clearance(c,foot,land);
}

static bool build_river(const MacroWorld *w,const RiverCaveMouth *intake,const RiverCaveMouth *outlet,
                        float cx,float cz,float sign,float reach,uint32_t id,QlcgCave *c) {
    RiverCavePoint a=intake->p,b=outlet->p;
    float length=hypotf(b.x-a.x,b.z-a.z);
    float high=intake->wet.level,low=outlet->wet.level,head=high-low;
    bool coast=outlet->wet.kind==WATER_KIND_SEA;
    bool swim=!coast && (id&0x200u);
    if(length<(coast?36:42) || length>109 || head<(coast?1.1f:6.2f) || head>25)return false;
    float nx=sign*(a.z-b.z)/length,nz=sign*(b.x-a.x)/length;
    RiverCavePoint dry;
    if(!shore_step(w,outlet,nx,nz,&dry))return false;

    float lower=low+qlcg_clampf(head*.12f,coast?.20f:.62f,coast?1.15f:1.45f);
    float upper=coast?fmaxf(lower+.42f,high-fmaxf(2.8f,head*.69f)):
        fmaxf(lower+1.45f,high-qlcg_clampf(head*.48f,4.45f,8.2f));
    float sink_stage=fminf(upper+(coast?.35f:.45f),(high+upper)*.5f);
    a.y=fminf(a.y-1.32f,high-1.73f);
    b.y=fminf(b.y-1.25f,low-1.72f);
    RiverCavePoint sink=route_point(a,b,nx,nz,.065f,7.8f,upper-(coast?1.90f:1.78f));
    RiverCavePoint pool=route_point(a,b,nx,nz,.22f,reach,upper-(coast?2.38f:2.32f));
    RiverCavePoint bank=route_point(a,b,nx,nz,swim?.43f:.40f,reach+1.0f,pool.y);
    RiverCavePoint weir=route_point(a,b,nx,nz,.49f,reach+1.2f,upper-(coast?.62f:.55f));
    RiverCavePoint plunge=route_point(a,b,nx,nz,.57f,reach-1.0f,lower-(coast?1.90f:1.8f));
    RiverCavePoint bend=route_point(a,b,nx,nz,.70f,reach,lower-(swim?3.34f:2.20f));
    RiverCavePoint throat=route_point(a,b,nx,nz,.78f,reach-6.2f,lower-(swim?2.91f:coast?1.88f:1.82f));
    RiverCavePoint return_pool=route_point(a,b,nx,nz,.87f,reach-4.0f,lower-(coast?2.05f:2.0f));
    RiverCavePoint walk=route_point(a,b,nx,nz,.26f,reach+(coast?6.8f:6.6f),upper+.35f);
    RiverCavePoint shelf=route_point(a,b,nx,nz,.33f,reach-8.2f,upper+.58f);
    RiverCavePoint landing=route_point(a,b,nx,nz,.70f,reach+(coast?6.8f:5.75f),
        fmaxf(lower+.28f,qlcg_lerpf(walk.y,dry.y,.76f)));
    RiverCavePoint lower_walk=route_point(a,b,nx,nz,.91f,reach*.5f+3.8f,
        fmaxf(low+.28f,qlcg_lerpf(landing.y,dry.y,.69f)));
    RiverCavePoint swim_in=cross_point(plunge,bend,.56f),swim_out=cross_point(throat,b,.5f);
    float exit_water=qlcg_lerpf(lower,low,.5f);
    if(fabsf(landing.y-walk.y)>.34f*hypotf(landing.x-walk.x,landing.z-walk.z) ||
       fabsf(lower_walk.y-landing.y)>.34f*hypotf(lower_walk.x-landing.x,lower_walk.z-landing.z) ||
       fabsf(dry.y-lower_walk.y)>.34f*hypotf(dry.x-lower_walk.x,dry.z-lower_walk.z))return false;

    *c=(QlcgCave){.id=id,.kind=CAVE_KIND_UNDERGROUND_TUNNEL,.landform=CAVE_FORM_RIVER,
        .secondary_form=coast?CAVE_FORM_SEA_WINDOW:0,
        .portal_count=2,.portal_x={a.x,b.x},.portal_y={intake->p.y,outlet->p.y},.portal_z={a.z,b.z},
        .portal_r={7.8f,coast?16.f:12.5f},.river_intake=port(intake),.river_outlet=port(outlet),
        .river_flow=fminf(1.6f,intake->wet.discharge*.27f)};
    if(swim) {
        add_channel(c,a,pool,2.7f,3.10f,high,upper,1.75f,CAVE_WATER_SLOPE,1u);
        c->segs[c->seg_count-1].cap_rx=1.65f;
        add_channel(c,swim_in,landing,2.1f,3.05f,lower,lower,1.6f,CAVE_WATER_LEVEL,0);
    } else {
        add_channel(c,a,sink,2.7f,coast?2.58f:3.55f,high,sink_stage,1.75f,CAVE_WATER_SLOPE,1u);
        add_channel(c,sink,pool,3.2f,coast?2.63f:3.4f,sink_stage,upper,2.25f,CAVE_WATER_SLOPE,0);
    }
    add_channel(c,pool,bank,coast?5.1f:6.2f,coast?3.25f:4.4f,upper,upper,coast?4.2f:5.0f,CAVE_WATER_LEVEL,0);
    if(!swim)add_channel(c,bank,weir,2.6f,coast?2.05f:2.65f,upper,upper,2.05f,CAVE_WATER_LEVEL,0);
    add_channel(c,weir,plunge,2.75f,coast?2.75f:3.35f,upper,lower,1.7f,CAVE_WATER_FALL,0);
    add_channel(c,plunge,bend,4.7f,coast?3.35f:4.25f,lower,lower,3.7f,CAVE_WATER_LEVEL,0);
    c->segs[c->seg_count-1].cap_rx=2.1f;
    add_channel(c,bend,throat,2.85f,swim?2.40f:1.46f,lower,lower,2.85f,CAVE_WATER_LEVEL,0);
    const QlcgCaveSegment *seal=c->segs+c->seg_count-1;
    if(coast) {
        add_channel(c,throat,return_pool,4.0f,2.62f,lower,lower,3.1f,CAVE_WATER_LEVEL,0);
        c->segs[c->seg_count-1].cap_rx=1.65f;
    }
    add_channel(c,coast?return_pool:throat,b,3.1f,coast?2.95f:3.7f,lower,low,2.1f,CAVE_WATER_SLOPE,0);
    if(!coast)c->segs[c->seg_count-1].cap_rx=1.7f;
    if(c->secondary_form==CAVE_FORM_SEA_WINDOW)c->segs[c->seg_count-1].feature=CAVE_SEG_WINDOW;
    add_passage(c,walk,landing,2.5f,coast?2.60f:2.95f,CAVE_SEG_BANK,0);
    if(!coast)add_passage(c,landing,lower_walk,2.40f,2.73f,CAVE_SEG_WALK,0);
    add_passage(c,coast?landing:lower_walk,dry,2.65f,coast?2.30f:3.0f,CAVE_SEG_WALK,2u);
    if(swim) {
        add_channel(c,swim_out,lower_walk,2.1f,2.80f,exit_water,exit_water,1.6f,CAVE_WATER_LEVEL,0);
    } else if(!(id&1u) && !c->secondary_form && !qlcg_cave_portal_reserved(w,shelf.x,shelf.z)) {
        RiverCavePoint toe=route_point(a,b,nx,nz,.29f,reach-3.8f,upper+.30f);
        add_passage(c,toe,shelf,2.65f,3.15f,CAVE_SEG_SHELF,0);
    }
    qlcg_cave_bounds(c);
    if(fmaxf(c->max_x-cx,cx-c->min_x)>112 || fmaxf(c->max_z-cz,cz-c->min_z)>112)return false;
    if(swim && (!swim_clearance(c,swim_in,bend) || !swim_clearance(c,bend,throat) ||
       !swim_clearance(c,throat,swim_out) || !swim_ramp(c,swim_in,landing,lower) ||
       !swim_ramp(c,swim_out,lower_walk,exit_water)))return false;
    return buried_passages(w,c) && supported_bank(c) && sealed_channel(c,seal,swim) &&
        bed_contact(w,c,intake) && bed_contact(w,c,outlet) &&
        qlcg_cave_shape_at(c,dry.x,dry.y+.21f,dry.z)>.06f;
}

static bool orient_river(const MacroWorld *w,const RiverCaveMouth *a,const RiverCaveMouth *b,
                         float cx,float cz,uint32_t id,QlcgCave *out) {
    float sign=(id&4u)?-1.f:1.f;
    bool coast=b->wet.kind==WATER_KIND_SEA;
    QlcgCave candidate;
    float near=coast?12:16,far=coast?18:22;
    if(build_river(w,a,b,cx,cz,sign,near,id,&candidate) || build_river(w,a,b,cx,cz,-sign,near,id,&candidate) ||
       build_river(w,a,b,cx,cz,sign,far,id,&candidate) || build_river(w,a,b,cx,cz,-sign,far,id,&candidate) ||
       (coast && (build_river(w,a,b,cx,cz,sign,25,id,&candidate) || build_river(w,a,b,cx,cz,-sign,25,id,&candidate)))) {
        *out=candidate;
        return true;
    }
    return false;
}

static bool coastal_river(const MacroWorld *w,const SourceRiverEdge *e,const RiverCaveMouth *a,
                          float cx,float cz,float span,uint32_t id,QlcgCave *out) {
    if(e->target_kind!=0 || a->wet.level<1.1f || a->wet.level>25 ||
       e->points[e->count-1].arc-a->wet.station.arc>103)return false;
    RiverCurve *c=qlcg_river_curve_at(w,e->target);
    if(!c || !c->sea_mouth || !isfinite(c->inlet.arc) || fabs(c->inlet.arc-e->receiver_arc)>75)return false;
    double arcs[]={c->inlet.arc+3,c->inlet.arc+6,c->inlet.arc+11,c->inlet.arc+17};
    RiverCavePoint points[4];
    for(int i=0;i<4;i++)points[i]=arc_point(w,c->points,c->count,arcs[i],cx);
    for(int i=0;i<4;i++) {
        if(arcs[i]<e->receiver_arc)continue;
        RiverCaveMouth b;
        if(own_point(points[i],cx,cz,span) && sea_mouth(w,points[i],&b) && orient_river(w,a,&b,cx,cz,id,out))return true;
    }
    return false;
}

static RiverCavePoint coast_point(const MacroWorld *w,const RiverCurve *c,double arc,float cx,float side) {
    RiverCavePoint a=arc_point(w,c->points,c->count,arc-4,cx),b=arc_point(w,c->points,c->count,arc+4,cx);
    RiverCavePoint p=arc_point(w,c->points,c->count,arc,cx);
    float dx=b.x-a.x,dz=b.z-a.z,len=hypotf(dx,dz);
    if(len>.25f) {
        float half=(float)c->points[path_arc_end(c->points,c->count,arc)].width;
        p.x-=dz/len*half*side;p.z+=dx/len*half*side;
    }
    return p;
}

static bool estuary(const MacroWorld *w,const RiverCurve *c,float cx,float cz,float span,uint32_t id,QlcgCave *out) {
    static const float runs[]={48,62,76,91,105};
    static const float sides[]={0,.65f,-.65f,.87f,-.87f};
    for(int j=0;j<5;j++) {
        for(int sea_run=4;sea_run<=16;sea_run+=6) {
            RiverCavePoint p=coast_point(w,c,c->inlet.arc+sea_run,cx,sides[j]);
            RiverCaveMouth b;
            if(!own_point(p,cx,cz,span) || !sea_mouth(w,p,&b))continue;
            for(int k=0;k<5;k++) {
                p=coast_point(w,c,c->inlet.arc-runs[k],cx,sides[j]);
                RiverCaveMouth a;
                if(!own_point(p,cx,cz,span) || !river_mouth(w,c->cell,QLCG_RIVER_STATION_MACRO,p,&a))continue;
                if(orient_river(w,&a,&b,cx,cz,id,out))return true;
            }
        }
    }
    return false;
}

static bool macro_coast_river(const MacroWorld *w,int cell,float cx,float cz,float span,uint32_t id,QlcgCave *out) {
    for(int i=0;i<9;i++) {
        int from=i?w->neighbors[cell*8+i-1]:cell;
        int into=from>=0?w->receiver[from]:-1;
        if(into<0 || w->water[into]!=1 || qlcg_river_main_width(w,from)<=0)continue;
        RiverCurve *c=qlcg_river_curve_at(w,from);
        if(!c || !isfinite(c->inlet.arc) || c->inlet.arc<=42 ||
           fabsf(wrap_near(w,(float)c->inlet.wx,cx)-cx)>span*.5f+fminf(150,(float)c->inlet.half_width) ||
           fabsf((float)c->inlet.wz-cz)>80+fminf(150,(float)c->inlet.half_width))continue;
        c->pin_count++;
        bool found=estuary(w,c,cx,cz,span,id,out);
        c->pin_count--;
        if(found)return true;
    }
    return false;
}

static bool river_edge(const MacroWorld *w,int cell,const SourceRiverEdge *e,double middle,
                       float cx,float cz,float span,uint32_t id,QlcgCave *out) {
    static const float runs[]={74,57,94};
    const double end=e->points[e->count-1].arc;
    for(int i=0;i<3;i++) {
        double start=qlcg_clampd(middle-runs[i]*.54,5,fmax(5,end-30));
        RiverCavePoint p=arc_point(w,e->points,e->count,start,cx);
        if(!own_point(p,cx,cz,span))continue;
        RiverCaveMouth a,b;
        if(!river_mouth(w,cell,e->source+1,p,&a))continue;
        if(coastal_river(w,e,&a,cx,cz,span,id,out))return true;
        double arrive=start+runs[i];
        if(arrive>=end-4)continue;
        p=arc_point(w,e->points,e->count,arrive,cx);
        if(!own_point(p,cx,cz,span) || !river_mouth(w,cell,e->source+1,p,&b) ||
           b.wet.station.arc<a.wet.station.arc+28)continue;
        if(orient_river(w,&a,&b,cx,cz,id,out))return true;
    }
    return false;
}

bool qlcg_cave_river_site(const MacroWorld *w,float cx,float cz,float span,uint32_t seed,QlcgCave *out) {
    int cell=qlcg_world_cell_at_wxz(w,cx,cz);
    uint32_t id=qlcg_hash_u32(seed^0x4b415253u);
    if((qlcg_hash_u32(seed^0x434f4153u)&1u) && macro_coast_river(w,cell,cx,cz,span,id,out))return true;
    if(qlcg_hash_u32(seed^0x464f524du)&1u)return false;
    const SourceRiverNetwork *n=qlcg_source_network(w,cell,1);
    if(!n)return false;
    SurfacePoint q=qlcg_frame_local(&n->frame,cx,cz);
    for(int i=0;i<n->edge_count;i++) {
        const SourceRiverEdge *e=n->edges+i;
        if(e->count<2 || e->points[e->count-1].arc<48)continue;
        double distance,t;
        int k=qlcg_river_index_nearest(&e->spatial,e->points,q.x,q.z,&distance,&t);
        if(k<0 || distance>104)continue;
        double middle=qlcg_mixd(e->points[k].arc,e->points[k+1].arc,t);
        if(river_edge(w,n->cell,e,middle,cx,cz,span,id,out))return true;
    }
    return false;
}

static float horizontal_span(RiverCavePoint a,RiverCavePoint b) {
    return hypotf(a.x-b.x,a.z-b.z);
}

static bool hill_opening(const MacroWorld *w,RiverCavePoint *mouth,RiverCavePoint *foyer) {
    float h,wl,e,wg,n,s;
    qlcg_cave_sample_ground(w,mouth->x,mouth->z,&h,&wl);
    if(h<wl+.25f || qlcg_cave_portal_reserved(w,mouth->x,mouth->z))return false;
    qlcg_cave_sample_ground(w,mouth->x+5,mouth->z,&e,NULL);
    qlcg_cave_sample_ground(w,mouth->x-5,mouth->z,&wg,NULL);
    qlcg_cave_sample_ground(w,mouth->x,mouth->z+5,&s,NULL);
    qlcg_cave_sample_ground(w,mouth->x,mouth->z-5,&n,NULL);
    float dx=e-wg,dz=s-n,length=hypotf(dx,dz);
    if(length<1.9f)return false;
    float rise;
    *foyer=(RiverCavePoint){mouth->x+dx/length*12.f,h-1.30f,mouth->z+dz/length*12.f};
    qlcg_cave_sample_ground(w,foyer->x,foyer->z,&rise,NULL);
    if(rise<h+2.25f)return false;
    mouth->y=h-.22f;
    return true;
}

static bool group_clearance(const QlcgCave *c) {
    for(int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        if(s->feature==CAVE_SEG_WINDOW)continue;
        RiverCavePoint a={s->ax,s->ay,s->az},b={s->bx,s->by,s->bz};
        for(int k=0;k<=4;k++) {
            RiverCavePoint p=cross_point(a,b,k*.25f);
            if(qlcg_cave_shape_at(c,p.x,p.y+1.67f,p.z)<.16f)return false;
        }
    }
    return true;
}

static bool river_overlook(const QlcgCave *river,QlcgCave *dry,RiverCavePoint joint,RiverCavePoint *target) {
    const QlcgCaveSegment *pool=NULL;
    for(int i=0;i+1<river->seg_count;i++)if(river->segs[i].water_kind==CAVE_WATER_FALL){pool=river->segs+i+1;break;}
    if(!pool)return false;
    *target=(RiverCavePoint){qlcg_lerpf(pool->bx,pool->ax,.23f),pool->water_b+.015f,
        qlcg_lerpf(pool->bz,pool->az,.23f)};
    float run=horizontal_span(joint,*target);
    if(run<9 || run>28 || qlcg_cave_shape_at(river,target->x,target->y,target->z)<.24f)return false;
    RiverCavePoint eye=joint;eye.y+=1.56f;
    if(eye.y<target->y+2.f)return false;
    RiverCavePoint sill=cross_point(eye,*target,1-1.65f/run),start=joint;
    sill.y-=.45f;start.y+=.65f;
    add_passage(dry,start,sill,1.32f,1.70f,CAVE_SEG_WINDOW,0);
    return true;
}

static bool unobstructed_window(const QlcgCave *river,const QlcgCave *dry,RiverCavePoint joint,RiverCavePoint target) {
    joint.y+=1.56f;
    float dx=target.x-joint.x,dz=target.z-joint.z,run=hypotf(dx,dz);
    int count=(int)ceilf(run/.35f);
    for(int i=0;i<=count;i++) {
        RiverCavePoint p=cross_point(joint,target,(float)i/count);
        if(fmaxf(qlcg_cave_shape_at(river,p.x,p.y,p.z),qlcg_cave_shape_at(dry,p.x,p.y,p.z))<.06f)return false;
    }
    for(int j=3;j<=6;j++)for(int sign=-1;sign<=1;sign+=2) {
        RiverCavePoint wall=cross_point(joint,target,j*.12f);
        wall.x-=dz/run*sign*3.15f;wall.z+=dx/run*sign*3.15f;
        if(fmaxf(qlcg_cave_shape_at(river,wall.x,wall.y,wall.z),qlcg_cave_shape_at(dry,wall.x,wall.y,wall.z))<-.1f)return true;
    }
    return false;
}

static bool make_high_gallery(const MacroWorld *w,const QlcgCave *river,RiverCavePoint low,
                              RiverCavePoint mouth,RiverCavePoint foyer,float cx,float cz,uint32_t key,QlcgCave *out) {
    float run=horizontal_span(low,foyer),rise=foyer.y-low.y;
    if(run<28 || run>120 || rise<6 || rise>run*.29f)return false;
    RiverCavePoint joint=cross_point(low,foyer,11.f/run);
    RiverCavePoint near=cross_point(low,foyer,20.f/run),bend=cross_point(low,foyer,.54f);
    QlcgCave dry={.id=qlcg_hash_u32(river->id^0x41524d53u),.kind=CAVE_KIND_UNDERGROUND_TUNNEL,
        .landform=CAVE_FORM_BEDDING,.portal_count=1,.portal_x={mouth.x,mouth.x},.portal_y={mouth.y},
        .portal_z={mouth.z,mouth.z},.portal_r={7.4f},.joint_id=key};
    add_passage(&dry,mouth,foyer,2.65f,2.95f,CAVE_SEG_WALK,1u);
    add_passage(&dry,foyer,bend,3.2f,3.30f,CAVE_SEG_HALL,0);
    add_passage(&dry,bend,near,2.75f,3.12f,CAVE_SEG_BANK,0);
    RiverCavePoint target;
    if(!river_overlook(river,&dry,joint,&target))return false;
    add_passage(&dry,near,joint,2.75f,3.12f,CAVE_SEG_JOINT,0);
    qlcg_cave_bounds(&dry);
    if(fmaxf(dry.max_x-cx,cx-dry.min_x)>112 || fmaxf(dry.max_z-cz,cz-dry.min_z)>112)return false;
    if(!buried_passages(w,&dry) || !group_clearance(&dry) || !unobstructed_window(river,&dry,joint,target) ||
       qlcg_cave_shape_at(&dry,mouth.x,mouth.y+.21f,mouth.z)<.08f)return false;
    *out=dry;
    return true;
}

bool qlcg_cave_river_group(const MacroWorld *w,QlcgCave *river,float cx,float cz,float span,
                           uint32_t key,QlcgCave *out) {
    if(river->landform!=CAVE_FORM_RIVER || river->secondary_form || river->seg_count>=QLCG_CAVE_MAX_SEGS)return false;
    const QlcgCaveSegment *bank=NULL;
    for(int i=0;i<river->seg_count && !bank;i++)if(river->segs[i].feature==CAVE_SEG_BANK)bank=river->segs+i;
    if(!bank)return false;
    RiverCavePoint low={bank->bx,bank->by,bank->bz};
    float dx=cx-low.x,dz=cz-low.z,run=hypotf(dx,dz);
    if(run<18 || run>180)return false;
    dx/=run;dz/=run;
    static const float distances[]={52,67,82,98};
    static const float offsets[]={0,12,-12,24,-24,36,-36,48,-48};
    for(int i=0;i<4;i++)for(int j=0;j<9;j++) {
        RiverCavePoint mouth={low.x+dx*distances[i]-dz*offsets[j],0,low.z+dz*distances[i]+dx*offsets[j]},foyer;
        if(!own_point(mouth,cx,cz,span) || !hill_opening(w,&mouth,&foyer))continue;
        QlcgCave dry;
        if(!make_high_gallery(w,river,low,mouth,foyer,cx,cz,key,&dry))continue;
        const QlcgCaveSegment *link=dry.segs+dry.seg_count-1;
        RiverCavePoint joint={link->bx,link->by,link->bz};
        QlcgCave pair=*river;
        add_passage(&pair,low,joint,link->rx,link->ry*2,CAVE_SEG_JOINT,0);
        qlcg_cave_bounds(&pair);
        if(!buried_passages(w,&pair))continue;
        pair.joint_id=key;
        *river=pair;
        *out=dry;
        return true;
    }
    return false;
}
