#include "cave_works_internal.h"
#include "cave_sites_internal.h"
#include "cave_water.h"
#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "systems/world/settlement/world_farm_surface.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/road/world_road.h"
#include "systems/world/surface/world_surface_dirty.h"
#include <math.h>
#include <stdlib.h>

bool qlcg_cave_work_protected(const MacroWorld *w,float x,float z,float r) {
    int x0=(int)floorf((x-r)/32),x1=(int)floorf((x+r)/32);
    int z0=(int)floorf((z-r)/32),z1=(int)floorf((z+r)/32);
    for(int cx=x0;cx<=x1;cx++) for(int cz=z0;cz<=z1;cz++) {
        float wx=(float)qlcg_cave_wrap_x(w,(cx+.5)*32),wz=(cz+.5f)*32;
        int col=(int)floorf(wx/32);
        QlcgFarmSurface farm;
        if(qlcg_lot_at(w,col,cz) || qlcg_cave_portal_reserved(w,wx,wz) ||
           qlcg_farm_surface_at(&farm,w,col,cz)) return true;
    }
    return false;
}
static float snap(float f) {return roundf(f*4)*.25f;}
bool qlcg_cave_route_valid(const CaveRoute *r) {
    if(!r || r->count<2 || r->count>CAVE_ROUTE_POINTS || r->width_q<12 || r->width_q>32 ||
       r->height_q<10 || r->height_q>24) return false;
    float length=0;
    for(int i=0;i<r->count;i++){
        CavePoint p=r->points[i];
        if(!isfinite(p.x)||!isfinite(p.z)||!isfinite(p.y)||fabsf(p.x)>100000000 ||
           fabsf(p.z)>100000000 || p.y<QLCG_WORLD_MIN_Y || p.y>QLCG_WORLD_MAX_Y ||
           snap(p.x)!=p.x || snap(p.y)!=p.y || snap(p.z)!=p.z) return false;
        if(i) {
            CavePoint a=r->points[i-1];float step=hypotf(p.x-a.x,p.z-a.z);
            if(step<2 || fabsf(p.y-a.y)>step*.32492f) return false;
            length+=step;
        }
    }
    return length>=8 && length<=CAVE_ROUTE_SPAN;
}
static CaveWorkResult inspect(const MacroWorld *w,const CaveRoute *route) {
    float lengths[CAVE_ROUTE_POINTS]={0};
    for(int i=1;i<route->count;i++) {
        CavePoint a=route->points[i-1],b=route->points[i];
        lengths[i]=lengths[i-1]+hypotf(b.x-a.x,b.z-a.z);
    }
    float total=lengths[route->count-1],width=route->width_q*.125f,height=route->height_q*.25f;
    bool roof=false;
    for(int i=1;i<route->count;i++) {
        CavePoint a=route->points[i-1],b=route->points[i];
        float span=lengths[i]-lengths[i-1],nx=(a.z-b.z)/span,nz=(b.x-a.x)/span;
        int steps=(int)ceilf(span);
        for(int j=0;j<=steps;j++) {
            float t=(float)j/steps,along=lengths[i-1]+span*t;
            float end_dist=fminf(along,total-along),x=a.x+t*(b.x-a.x),z=a.z+t*(b.z-a.z),y=a.y+t*(b.y-a.y);
            if(qlcg_world_flat(w) && (fabsf(x)+width>=w->circumference*.5f || fabsf(z)+width>=qlcg_world_depth(w)*.5f)) return CAVE_WORK_WATER;
            if(qlcg_cave_work_protected(w,x,z,width)) return CAVE_WORK_LAND;
            for(int side=-1;side<=1;side++) {
                float h,water,wx=(float)qlcg_cave_wrap_x(w,x+side*nx*width);
                qlcg_cave_sample_ground(w,wx,z+side*nz*width,&h,&water);
                if(!isfinite(h))return CAVE_WORK_COVER;
                float cover=h-y-height;
                if(water>h+.10f && (end_dist<6 || (!w->opt.cave_generation && cover<3))) return CAVE_WORK_WATER;
                if(water>h+.10f && end_dist>=6 && y>=h-.2f)return CAVE_WORK_COVER;
                if(end_dist<.01f && side==0 && (h<y-.75f || h>y+height-.25f)) return CAVE_WORK_COVER;
                if(end_dist>=8 && cover<1 && !(w->opt.cave_generation && water>h+.10f)) return CAVE_WORK_COVER;
                if(side==0 && end_dist>=3 && cover>=1)roof=true;
            }
        }
    }
    return roof?CAVE_WORK_OK:CAVE_WORK_COVER;
}
CaveWorkResult qlcg_cave_route_plan(const MacroWorld *w,const CavePoint *points,int count,CaveRoute *route) {
    if(!w||!route||!points||count<2||count>CAVE_ROUTE_POINTS) return CAVE_WORK_POINTS;
    *route=(CaveRoute){.count=(uint8_t)count,.width_q=20,.height_q=14};
    float along[CAVE_ROUTE_POINTS]={0};
    for(int i=0;i<count;i++){
        CavePoint p=points[i];
        if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)||fabsf(p.x)>100000000 || fabsf(p.z)>100000000 ||
           p.y<QLCG_WORLD_MIN_Y || p.y>QLCG_WORLD_MAX_Y) return CAVE_WORK_POINTS;
        double x=qlcg_cave_wrap_x(w,p.x);
        if(i)x=qlcg_world_wrap_near_d(w,x,route->points[0].x);
        route->points[i]=(CavePoint){snap((float)x),snap(p.y-1),snap(p.z)};
        if(i){
            CavePoint a=route->points[i-1],b=route->points[i];
            float length=hypotf(b.x-a.x,b.z-a.z);
            if(length<2) return CAVE_WORK_LENGTH;
            along[i]=along[i-1]+length;
        }
    }
    float total=along[count-1],start=route->points[0].y,rise=route->points[count-1].y-start;
    if(total<8||total>CAVE_ROUTE_SPAN) return CAVE_WORK_LENGTH;
    for(int i=1;i<count-1;i++)route->points[i].y=snap(start+rise*along[i]/total);
    return qlcg_cave_route_valid(route)?inspect(w,route):CAVE_WORK_GRADE;
}
static void mark_route(MacroWorld *w,const CaveRoute *r) {
    qlcg_cave_water_changed(w);
    for(int i=1;i<r->count;i++){
        CavePoint a=r->points[i-1],b=r->points[i];float pad=r->width_q*.125f+2;
        qlcg_world_tunnel_dirty(w,a.x,a.z,b.x,b.z,pad+3);
        CaveWorks *e=w->cave_works;
        int minx=(int)floorf((fminf(a.x,b.x)-pad)/8),maxx=(int)floorf((fmaxf(a.x,b.x)+pad)/8);
        int minz=(int)floorf((fminf(a.z,b.z)-pad)/8),maxz=(int)floorf((fmaxf(a.z,b.z)+pad)/8);
        for(int x=minx;x<=maxx && e->tile_count;x++){
            int key=(int)floor(qlcg_cave_wrap_x(w,x*8.0+4)/8);
            int pos=qlcg_cave_tile_index(e,(CaveTileKey){key,minz,INT32_MIN});
            for(;pos<e->tile_count && e->tiles[pos].key.x==key && e->tiles[pos].key.z<=maxz;pos++)
                e->tiles[pos].filter=true;
        }
    }
}
CaveWorkResult qlcg_cave_route_commit(MacroWorld *w,const CaveRoute *route) {
    if(!w || !qlcg_cave_route_valid(route))return CAVE_WORK_POINTS;
    CaveWorkResult result=inspect(w,route);
    if(result!=CAVE_WORK_OK)return result;
    if(!w->cave_works)w->cave_works=calloc(1,sizeof(CaveWorks));
    if(!w->cave_works || !qlcg_cave_append_route(w->cave_works,route))return CAVE_WORK_LIMIT;
    qlcg_cave_index_routes(w->cave_works);
    qlcg_road_attach_tunnel(w,0x80000000u+qlcg_cave_route_count(w)-1,route);
    mark_route(w,route);
    return CAVE_WORK_OK;
}
bool qlcg_cave_route_undo(MacroWorld *w,unsigned count) {
    if(!count || count!=qlcg_cave_route_count(w))return false;
    CaveWorks *e=w->cave_works;int id=--e->route_count,n=0;
    qlcg_road_detach_tunnel(w,0x80000000u+(unsigned)id);
    qlcg_cave_forget_route(w,0x80000000u+(unsigned)id);
    for(int i=0;i<e->ref_count;i++)if(e->refs[i].id!=id)e->refs[n++]=e->refs[i];
    e->ref_count=n;mark_route(w,&e->routes[id]);return true;
}
