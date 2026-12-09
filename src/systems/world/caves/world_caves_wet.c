#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/surface/surface_coast.h"
#include "systems/world/surface/surface_macro.h"

static QlcgCaveSegment arch(float x,float y,float z,float ex,float ey,float ez,float radius,float height,float sky_a,float sky_b) {
    return (QlcgCaveSegment){.ax=x,.ay=y,.az=z,.bx=ex,.by=ey,.bz=ez,.rx=radius,.ry=height*.5f,
        .floor_flat=.85f,.noise_amp=.24f,.sky_a=sky_a,.sky_b=sky_b};
}

void qlcg_cave_pond(QlcgCave *c) {
    QlcgCaveSegment *shore=c->segs, *deep=c->segs+1;
    float level=deep->by-.35f;
    for(int i=2;i<c->seg_count;i++)if(!c->segs[i].fissure_axis)
        level=fminf(level,fminf(c->segs[i].ay,c->segs[i].by)-.25f);
    c->kind=CAVE_KIND_POND;
    c->water_level=level;
    c->spring_rate=c->id%5==0?.035f:0;
    shore->ay=level-2.25f;
    shore->by=deep->ay=level-.75f;
    shore->rx+=1.6f;
    shore->ry+=.85f;
}

static bool shore_cave(const MacroWorld *w,float x,float z,float cell,uint32_t id,QlcgCave *c) {
    SurfaceMacroContext ctx=qlcg_macro_context(w,x,z);
    int sea=(w->water[ctx.a]==1)+(w->water[ctx.b]==1)+(w->water[ctx.c]==1)+(w->water[ctx.d]==1);
    if(!sea || sea==4 || id%4) return false;
    float h;
    qlcg_cave_sample_ground(w,x,z,&h,NULL);
    if(fabsf(h)>130) return false;
    static const float dirs[][2]={{1,0},{0,1},{.7071f,.7071f},{.7071f,-.7071f}};
    for(int j=0;j<4;j++){
        float ux=dirs[j][0],uz=dirs[j][1],r=fminf(76,cell*.48f),a,b;
        qlcg_cave_sample_ground(w,x-r*ux,z-r*uz,&a,NULL);
        qlcg_cave_sample_ground(w,x+r*ux,z+r*uz,&b,NULL);
        if(a>b){float swap=a;a=b;b=swap;ux=-ux;uz=-uz;}
        if(a>-.45f || b<4)continue;
        float lo=-r,hi=r;
        for(int k=0;k<8;k++){
            float mid=(lo+hi)*.5f;
            qlcg_cave_sample_ground(w,x+ux*mid,z+uz*mid,&h,NULL);
            if(h<0)lo=mid;else hi=mid;
        }
        float px=x+ux*lo,pz=z+uz*lo;
        CoastSample coast;
        qlcg_natural_detail_coast(w,px,pz,&coast);
        if(coast.rock<.32f || coast.weight<.05f)continue;
        SurfaceWater ocean;
        qlcg_sample_water(w,px-4*ux,pz-4*uz,0,&ocean,NULL);
        if(ocean.kind!=WATER_KIND_SEA || qlcg_cave_portal_reserved(w,px,pz))continue;
        float endx=px+ux*26,endz=pz+uz*26;
        qlcg_cave_sample_ground(w,endx,endz,&h,NULL);
        if(h<ocean.level+5.5f)continue;
        float y=ocean.level;
        *c=(QlcgCave){.id=id,.kind=CAVE_KIND_SEA,.seg_count=2,.portal_count=1,.water_level=y};
        c->portal_x[0]=px;c->portal_z[0]=pz;c->portal_y[0]=y;c->portal_r[0]=5.3f;
        c->segs[0]=arch(px-6*ux,y-1.55f,pz-6*uz,px+13*ux,y-1.1f,pz+13*uz,4.3f,5.0f,1,.23f);
        c->segs[1]=arch(c->segs[0].bx,y-1.1f,c->segs[0].bz,endx,y+.95f,endz,4,3.6f,.23f,.04f);
        if(id&8u)c->segs[c->seg_count++]=arch(px+10*ux,y-2,pz+10*uz,endx+uz*6,y-3.5f,endz-ux*6,2.3f,2.9f,.15f,.02f);
        c->segs[0].portal_mask=1;
        return true;
    }
    return false;
}

static bool curtain(const MacroWorld *w,float x,float z,float ux,float uz,uint32_t id,QlcgCave *c) {
    SurfaceWater lip,pool;
    qlcg_sample_water(w,x,z,0,&lip,NULL);
    if(lip.kind!=WATER_KIND_FALL || lip.discharge<=0)return false;
    float run=4,px=x,pz=z;
    for(;run<=22;run+=2){
        px=x+run*ux;pz=z+run*uz;
        qlcg_sample_water(w,px,pz,0,&pool,NULL);
        if(pool.depth>.04f && lip.level-pool.level>=3.4f)break;
    }
    if(run>22 || qlcg_cave_portal_reserved(w,px,pz))return false;
    float endx=x-ux*16,endz=z-uz*16,roof;
    qlcg_cave_sample_ground(w,endx,endz,&roof,NULL);
    float y=pool.level+.55f;
    if(roof<y+3.8f)return false;
    *c=(QlcgCave){.id=id,.kind=CAVE_KIND_CURTAIN,.portal_count=1,.seg_count=2,
        .water_level=pool.level,.lip_level=lip.level,.curtain_width=fminf(6,fmaxf(1,lip.width_m*.46f))};
    c->portal_x[0]=px;c->portal_z[0]=pz;c->portal_y[0]=pool.level;c->portal_r[0]=4.3f;
    c->segs[0]=arch(px+3*ux,pool.level-.7f,pz+3*uz,x,y,z,4.1f,4.3f,1,.4f);
    c->segs[1]=arch(x,y,z,endx,y+.4f,endz,4.4f,3.4f,.4f,.05f);
    c->segs[c->seg_count++]=arch(x+ux*3,pool.level-1.25f,z+uz*3,px,pool.level-.6f,pz,
        fmaxf(2.4f,c->curtain_width+.7f),3.3f,.38f,.9f);
    c->segs[0].portal_mask=1;
    return true;
}

static double longitude_delta(const MacroWorld *w,double dx) {
    return qlcg_world_dx_d(w,dx);
}

static bool fall_segment(const MacroWorld *w,const RiverVectorPoint *a,const RiverVectorPoint *b,
                         float cx,float cz,float span,uint32_t id,QlcgCave *c) {
    if(id%3 || a->fall<=0 || a->level-b->level<3.4)return false;
    double dx=longitude_delta(w,b->wx-a->wx),dz=b->wz-a->wz;
    double offset=longitude_delta(w,a->wx+.5*dx-cx);
    double length=hypot(dx,dz);
    if(length<1 || fabs(offset)>=span*.5 || fabs(a->wz+.5*dz-cz)>=80)return false;
    for(int i=0;i<5;i++){
        float t=.45f+i*.055f;
        float x=(float)(a->wx+t*dx),z=(float)(a->wz+t*dz);

        if(curtain(w,x,z,(float)(dx/length),(float)(dz/length),id,c))return true;
    }
    return false;
}

bool qlcg_cave_wet_site(const MacroWorld *w,float x,float z,float span,uint32_t seed,QlcgCave *out) {
    if(shore_cave(w,x,z,span,qlcg_hash_u32(seed^0x534541u),out))return true;
    int cell=qlcg_world_cell_at_wxz(w,x,z);
    const SourceRiverNetwork *n=qlcg_source_network(w,cell,1);
    if(n){
        SurfacePoint p=qlcg_frame_local(&n->frame,x,z);
        for(int j=0;j<n->edge_count;j++){
            const SourceRiverEdge *edge=n->edges+j;
            double d,t;int near=qlcg_river_index_nearest(&edge->spatial,edge->points,p.x,p.z,&d,&t);
            if(near<0 || d>118)continue;
            for(int k=near-2;k<=near+2;k++){
                if(k<0 || k+1>=edge->count)continue;
                uint32_t id=qlcg_hash_u32(n->sources[edge->source].seed^((unsigned)k*2654435761u)^0x46414c4cu);
                if(fall_segment(w,edge->points+k,edge->points+k+1,x,z,span,id,out))return true;
            }
        }
    }
    if(w->river_width[cell]<=0)return false;
    RiverCurve *curve=qlcg_river_curve_at(w,cell);
    if(!curve)return false;
    SurfacePoint p=qlcg_frame_local(&curve->frame,x,z);double distance,t;
    int nearest=qlcg_river_index_nearest(&curve->spatial,curve->points,p.x,p.z,&distance,&t);
    if(nearest<0 || distance>118 || !qlcg_river_ensure_profile(w,curve))return false;
    curve->pin_count++;
    bool found=false;
    const RiverVectorPoint *near=curve->points+nearest;
    double center=near->arc+t*(near[1].arc-near->arc),length=curve->points[curve->count-1].arc;
    for(int station=(int)fmax(1,floor((center-116)/8));station*8<fmin(center+116,length-8);station++){
        double arc=station*8.;
        double here=qlcg_river_curve_level(curve,arc),before=qlcg_river_curve_level(curve,arc-8);
        if(before-here>4 || here-qlcg_river_curve_level(curve,arc+8)<5.6)continue;
        uint32_t id=qlcg_hash_u32(w->opt.seed^(uint32_t)cell^((unsigned)station*2654435761u));
        if(id%3)continue;
        int k=qlcg_river_curve_arc_end(curve,arc);if(k<1 || k>=curve->count)continue;
        const RiverVectorPoint *a=curve->points+k-1,*b=a+1;
        t=(arc-a->arc)/fmax(.01,b->arc-a->arc);
        double dx=longitude_delta(w,b->wx-a->wx),dz=b->wz-a->wz;
        float px=(float)(a->wx+t*dx),pz=(float)(a->wz+t*dz),len=(float)hypot(dx,dz);
        if(len>0 && fabs(longitude_delta(w,(double)px-x))<span*.5 && fabsf(pz-z)<80 &&
           curtain(w,px,pz,(float)dx/len,(float)dz/len,id,out)){
            found=true;
            break;
        }
    }
    curve->pin_count--;
    return found;
}
