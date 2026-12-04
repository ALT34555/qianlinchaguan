#include "build_internal.h"
#include "systems/world/world_infinite.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { RoadPlanOp op;int previous; } BuildRoadStep;
static BuildRoadStep *steps;
static int used,capacity;
static RoadNetwork *preview;
static struct {
    int edge,count,index,press_x,press_y;
    bool moved,valid;
    RoadPoint points[ROAD_CONTROLS],press,original,candidate;
} grab={.edge=-1};

void build_road_cancel_pointer(void) {
    if(build.action==B_ROAD) build.area_drag=false;
    grab.edge=-1;grab.count=0;grab.moved=false;
}
const RoadNetwork *build_road_network(const MacroWorld *home) {
    return preview?preview:home->roads;
}
void build_road_set_tool(int tool) {
    if(build.mode || build.action!=B_ROAD || !build_flags_leader()) return;
    build_road_cancel_pointer();
    build.plan_pan_tool=false;
    build.road_tool=tool;
}
void build_road_history(bool redo) {
    build_road_cancel_pointer();
    if(!build.mode && build.action==B_ROAD && build.road_tool==ROAD_DRAW) {
        if(redo && build.road_points<build.road_redo_points) {build.road_points++;return;}
        if(!redo && build.road_points) {build.road_points--;return;}
    }
    build_history(redo);
}

void build_road_clear(void) {
    for(int i=0;i<used;i++) free((void *)steps[i].op.points);
    free(steps);steps=NULL;used=capacity=0;
    qlcg_road_dispose(preview);preview=NULL;
    build_road_cancel_pointer();
    build.road_redo_points=build.road_points=build.road_head=build.road_price=0;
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
static int road_hit(MacroWorld *home,RoadPoint p,float radius,RoadLeg *hit) {
    RoadNetwork *real=home->roads;
    if(preview) home->roads=preview;
    int id=qlcg_road_nearest(home,p,radius,hit);
    home->roads=real;
    if(id>=0) {
        const RoadEdge *e=build_road_network(home)->edges+id;
        if(e->tunnel || e->tier>1 || (e->faction>=0 && e->faction!=build.faction->id)) return -1;
    }
    return id;
}
static bool pick_road_control(MacroWorld *home,RoadPoint p,float radius) {
    RoadLeg hit;
    grab.edge=road_hit(home,p,radius,&hit);
    if(grab.edge<0) return false;
    const RoadNetwork *network=build_road_network(home);
    const RoadEdge *edge=network->edges+grab.edge;
    grab.count=edge->count+2;
    if(grab.count>ROAD_CONTROLS) {build_road_cancel_pointer();return false;}
    grab.index=-1;grab.moved=false;
    double closest=radius;
    for(int i=0;i<grab.count;i++) {
        RoadPoint q=grab.points[i]=qlcg_road_point(network,edge,i);
        double d=hypot(qlcg_road_dx(home,p.x,q.x),p.z-q.z);
        if(i>0 && i<grab.count-1 && d<=closest) {closest=d;grab.index=i;}
    }
    if(grab.index<0 && grab.count<ROAD_CONTROLS) {
        double distance=hit.start;
        for(int i=1;i<grab.count;i++) {
            RoadPoint a=grab.points[i-1],b=grab.points[i];
            double dx=qlcg_road_dx(home,a.x,b.x),dz=b.z-a.z,length=hypot(dx,dz);
            if(distance<=length && length>0) {
                double t=fmax(0.,distance)/length;
                memmove(grab.points+i+1,grab.points+i,(size_t)(grab.count-i)*sizeof(*grab.points));
                grab.points[i]=qlcg_road_canonical(home,(RoadPoint){a.x+t*dx,a.z+t*dz});
                grab.count++;grab.index=i;break;
            }
            distance-=length;
        }
    }
    if(grab.index>=0) grab.original=grab.points[grab.index];
    grab.press=p;
    return true;
}
bool build_road_pointer(UiContext *ui,bool hit,double wx,double wz,float radius) {
    if(build.mode || build.action!=B_ROAD || build.road_tool!=ROAD_GRAB) return false;
    double x,z;
    MacroWorld *home=hit?qlcg_infinite_resolve(build.world,wx,wz,&x,&z):NULL;
    hit=home && home==build_material_owner() && build_flags_leader();
    RoadPoint point=hit?qlcg_road_canonical(home,(RoadPoint){x,z}):(RoadPoint){0};
    if(hit && (ui->mouse_pressed || (ui->mouse_clicked && !build.area_drag)) &&
       pick_road_control(home,point,radius)) {
        build.area_drag=true;
        grab.press_x=ui->mouse_x;grab.press_y=ui->mouse_y;
    }
    if(!build.area_drag) return false;
    if(hit && grab.index>=0 && hypotf((float)(ui->mouse_x-grab.press_x),(float)(ui->mouse_y-grab.press_y))>5*ui->met.size) {
        RoadPoint p=qlcg_road_canonical(home,(RoadPoint){
            round(grab.original.x+qlcg_road_dx(home,grab.press.x,point.x)),round(grab.original.z+point.z-grab.press.z)});
        if(!grab.moved || p.x!=grab.candidate.x || p.z!=grab.candidate.z) {
            grab.moved=true;grab.candidate=p;grab.points[grab.index]=p;
            int tier=build_road_network(home)->edges[grab.edge].tier;
            grab.valid=qlcg_road_plan_line(home,build.faction,grab.points[grab.index-1],p,tier) &&
                qlcg_road_plan_line(home,build.faction,p,grab.points[grab.index+1],tier);
        }
        if(!ui->mouse_down && grab.valid) {
            RoadEdge edge=build_road_network(home)->edges[grab.edge];
            append(home,(RoadPlanOp){grab.points,grab.count,edge.tier,edge.style,grab.edge,true});
            build_road_cancel_pointer();
        }
    }
    if(!ui->mouse_down) {
        build.area_drag=false;
        if(grab.moved) build_road_cancel_pointer();
        ui_pointer_consume(ui);
    }
    return true;
}
bool build_road_point(double wx,double wz,bool finish) {
    double lx,lz;
    MacroWorld *home=qlcg_infinite_resolve(build.world,wx,wz,&lx,&lz);
    if(!home || home!=build_material_owner() || !build_flags_leader()) return false;
    RoadPoint p=qlcg_road_canonical(home,(RoadPoint){round(lx),round(lz)});
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(home,(int)floor(p.x/32),(int)floor(p.z/32),&t) || t.owner!=home || t.faction!=build.faction) return false;
    if(build.road_tool==ROAD_GRAB) return false;
    if(build.road_tool==ROAD_DELETE || build.road_style<0) {
        int id=road_hit(home,p,4,NULL);
        return id>=0 && append(home,(RoadPlanOp){.remove_id=id});
    }
    if(!build.road_points || p.x!=build.path[build.road_points-1].x || p.z!=build.path[build.road_points-1].z) {
        RoadPoint from=build.road_points?build.path[build.road_points-1]:p;
        if(build.road_points>=ROAD_CONTROLS || !qlcg_road_plan_line(home,build.faction,from,p,build.road_style/4)) return false;
        build.path[build.road_points++]=p;build.road_redo_points=build.road_points;
    }
    return !finish || build_road_finish();
}
bool build_road_cursor(double wx,double wz,RoadPoint *a,RoadPoint *b,bool *valid) {
    if(!build.road_points || build.action!=B_ROAD || build.road_tool!=ROAD_DRAW || build.road_style<0) return false;
    double x,z;
    const MacroWorld *home=qlcg_infinite_resolve(build.world,wx,wz,&x,&z);
    if(!home || home!=build_material_owner()) return false;
    *a=build.path[build.road_points-1];
    *b=qlcg_road_canonical(home,(RoadPoint){round(x),round(z)});
    static struct {const MacroWorld *world;RoadPoint a,b;uint32_t territory,surface,delta;int tier;bool valid;} cache;
    int tier=build.road_style/4;
    if(cache.world!=home || cache.a.x!=a->x || cache.a.z!=a->z || cache.b.x!=b->x || cache.b.z!=b->z ||
       cache.territory!=home->territory_revision || cache.surface!=home->surface_revision ||
       cache.delta!=home->delta_version || cache.tier!=tier) {
        cache.world=home;cache.a=*a;cache.b=*b;cache.tier=tier;
        cache.territory=home->territory_revision;cache.surface=home->surface_revision;cache.delta=home->delta_version;
        cache.valid=qlcg_road_plan_line(home,build.faction,*a,*b,tier);
    }
    *valid=cache.valid;
    return true;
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
    build.road_points=build.road_redo_points=0;return true;
}
void build_road_lines(void (*line)(RoadPoint,RoadPoint,int,void *),void *context) {
    MacroWorld *home=build_material_owner();
    if(!home) return;
    const RoadNetwork *real=home->roads;
    for(int i=0;preview && i<preview->edges_used;i++) {
        const RoadEdge *e=preview->edges+i;
        const RoadEdge *old=real && i<real->edges_used?real->edges+i:NULL;
        if(e->retired?(!old || old->retired):(old && !old->retired && e->style==old->style && e->tier==old->tier)) continue;
        for(int j=0;j<=e->count;j++)
            line(qlcg_road_point(preview,e,j),qlcg_road_point(preview,e,j+1),e->retired?-1:e->tier,context);
    }
    if(grab.edge>=0)
        for(int i=1;i<grab.count;i++) line(grab.points[i-1],grab.points[i],grab.moved && !grab.valid?-2:2,context);
    for(int i=1;i<build.road_points;i++) line(build.path[i-1],build.path[i],2,context);
}
