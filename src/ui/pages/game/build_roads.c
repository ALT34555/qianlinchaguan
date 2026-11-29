#include "build_internal.h"
#include "systems/world/world_infinite.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { RoadPlanOp op;int previous; } BuildRoadStep;
static BuildRoadStep *steps;
static int used,capacity;
static RoadNetwork *preview;

void build_road_clear(void) {
    for(int i=0;i<used;i++) free((void *)steps[i].op.points);
    free(steps);steps=NULL;used=capacity=0;
    qlcg_road_dispose(preview);preview=NULL;
    build.road_points=build.road_head=build.road_price=0;
}
bool build_road_prepare(MacroWorld *home,RoadNetwork **next,int *price) {
    int count=0;
    for(int i=build.road_head;i;i=steps[i-1].previous) count++;
    if(!count) {*next=NULL;*price=0;return true;}
    RoadPlanOp *ops=malloc((size_t)count*sizeof(*ops));
    if(!ops) return false;
    int at=count;
    for(int i=build.road_head;i;i=steps[i-1].previous) ops[--at]=steps[i-1].op;
    bool ok=qlcg_road_plan_prepare(home,build.faction,ops,count,next,price);
    free(ops);return ok;
}
void build_road_refresh(void) {
    RoadNetwork *next=NULL;int price=0;
    if(build_road_prepare(build_material_owner(),&next,&price)) {
        qlcg_road_dispose(preview);preview=next;build.road_price=price;
    } else {qlcg_road_dispose(preview);preview=NULL;}
}
static bool append(MacroWorld *home,RoadPlanOp op) {
    if(used==capacity) {
        int n=capacity?capacity*2:8;
        BuildRoadStep *v=realloc(steps,(size_t)n*sizeof(*v));
        if(!v) return false;
        steps=v;capacity=n;
    }
    if(op.count) {
        RoadPoint *points=malloc((size_t)op.count*sizeof(*points));
        if(!points) return false;
        memcpy(points,op.points,(size_t)op.count*sizeof(*points));op.points=points;
    }
    BuildAction a={.moves_road=true,.road_head=build.road_head,.road_price=build.road_price};
    steps[used]=(BuildRoadStep){op,build.road_head};build.road_head=++used;
    RoadNetwork *next=NULL;int price=0;
    if(!build_road_prepare(home,&next,&price)) {
        build.road_head=a.road_head;free((void*)steps[--used].op.points);return false;
    }
    qlcg_road_dispose(preview);preview=next;build.road_price=price;
    build_remember(a);return true;
}
bool build_road_point(double wx,double wz,bool finish) {
    double lx,lz;
    MacroWorld *home=qlcg_infinite_resolve(build.world,wx,wz,&lx,&lz);
    if(!home || home!=build_material_owner() || !build_flags_leader()) return false;
    RoadPoint p=qlcg_road_canonical(home,(RoadPoint){round(lx),round(lz)});
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(home,(int)floor(p.x/32),(int)floor(p.z/32),&t) || t.owner!=home || t.faction!=build.faction) return false;
    if(build.road_style<0) {
        RoadNetwork *real=home->roads;
        if(preview) home->roads=preview;
        int id=qlcg_road_nearest(home,p,4,NULL);
        home->roads=real;
        return id>=0 && append(home,(RoadPlanOp){.remove_id=id});
    }
    if(!build.road_points || p.x!=build.path[build.road_points-1].x || p.z!=build.path[build.road_points-1].z) {
        RoadPoint from=build.road_points?build.path[build.road_points-1]:p;
        if(build.road_points>=ROAD_CONTROLS || !qlcg_road_plan_line(home,build.faction,from,p,build.road_style/4)) return false;
        build.path[build.road_points++]=p;
    }
    return !finish || build_road_finish();
}
double build_road_length(void) {
    MacroWorld *w=build_material_owner();
    double d=0;
    for(int i=1;w && i<build.road_points;i++) d+=hypot(qlcg_road_dx(w,build.path[i-1].x,build.path[i].x),build.path[i].z-build.path[i-1].z);
    return d;
}
bool build_road_finish(void) {
    if(build.action!=B_ROAD || build.road_style<0 || build.road_points<2) return false;
    RoadPlanOp op={build.path,build.road_points,build.road_style/4,build.road_style%4,-1};
    if(!append(build_material_owner(),op)) return false;
    build.road_points=0;return true;
}
void build_road_lines(void (*line)(RoadPoint,RoadPoint,int,void *),void *context) {
    MacroWorld *home=build_material_owner();
    if(!home) return;
    for(int i=build.road_head;i;i=steps[i-1].previous) {
        const RoadPlanOp *op=&steps[i-1].op;
        for(int j=1;j<op->count;j++) line(op->points[j-1],op->points[j],op->tier,context);
        if(!op->count && preview && (unsigned)op->remove_id<(unsigned)preview->edges_used) {
            const RoadEdge *e=preview->edges+op->remove_id;
            for(int j=0;j<=e->count;j++) line(qlcg_road_point(preview,e,j),qlcg_road_point(preview,e,j+1),-1,context);
        }
    }
    for(int i=1;i<build.road_points;i++) line(build.path[i-1],build.path[i],2,context);
}
