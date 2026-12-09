#include "cave_water_internal.h"
#include "cave_sites.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "world_caves_internal.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

static int lower_y(const WaterGraph *g,const WaterBasin *b,double y) {
    int lo=0,hi=b->count;
    while(lo<hi){
        int mid=lo+(hi-lo)/2;
        if(g->cells[g->order[b->first+mid]].p.y<y)lo=mid+1;else hi=mid;
    }
    return lo;
}
double qlcg_water_capacity(const WaterGraph *g,int index,double level) {
    const WaterBasin *b=g->basins+index;
    double mid=floor(level+.5);
    int a=lower_y(g,b,mid),end=lower_y(g,b,mid+1);
    return a+(end-a)*(level-mid+.5);
}
void qlcg_water_set_level(const WaterGraph *g,WaterBasin *b) {
    int i=(int)(b-g->basins);
    int lo=b->anchor.y,hi=g->cells[g->order[b->first+b->count-1]].p.y;
    double volume=fmax(0,b->volume);
    while(lo<hi){
        int mid=lo+(hi-lo)/2;
        if(qlcg_water_capacity(g,i,mid+.5)<volume)lo=mid+1;else hi=mid;
    }
    int a=lower_y(g,b,lo),end=lower_y(g,b,lo+1);
    b->level=lo-.5+(volume-a)/fmax(1,end-a);
}
static int band(float arc){return (int)floorf(arc/8);}
static bool same_reach(RiverStation a,RiverStation b) {
    return a.cell==b.cell && a.source==b.source && band(a.arc)==band(b.arc);
}
static const SourceRiverEdge *edge_from(const SourceRiverNetwork *n,int source) {
    for(int i=0;n && i<n->edge_count;i++)if(n->edges[i].source==source)return n->edges+i;
    return NULL;
}
static double tributaries(const SourceRiverNetwork *n,int source,float arc,unsigned seen) {
    if(!n || source<0 || source>=n->source_count || source>=32 || (seen&(1u<<source)))return 0;
    seen|=1u<<source;
    double q=n->sources[source].discharge;
    for(int i=0;i<n->edge_count;i++){
        const SourceRiverEdge *e=n->edges+i;
        if(e->target_kind==1 && e->target==source && e->receiver_arc<=arc)
            q+=tributaries(n,e->source,INFINITY,seen);
    }
    return q;
}
typedef struct CaveRiverInputs {
    int cell,count;
    struct {int target;float join,discharge;} branches[SOURCE_RIVER_LIMIT];
} CaveRiverInputs;
static void remember_inputs(CaveWaterWorld *s,const SourceRiverNetwork *n) {
    if(!n || n->source_count>SOURCE_RIVER_LIMIT)return;
    for(int i=0;i<s->input_count;i++)if(s->inputs[i].cell==n->cell)return;
    if(!qlcg_cave_reserve((void**)&s->inputs,&s->input_cap,s->input_count+1,sizeof(*s->inputs)))return;
    CaveRiverInputs *v=s->inputs+s->input_count++;
    *v=(CaveRiverInputs){.cell=n->cell,.count=n->source_count};
    for(int i=0;i<n->source_count;i++){
        const SourceRiverEdge *e=edge_from(n,i);
        v->branches[i].target=e && e->target_kind==1?e->target:-1;
        v->branches[i].join=e?(float)e->receiver_arc:0;
        v->branches[i].discharge=(float)tributaries(n,i,INFINITY,0);
    }
}
void qlcg_water_route(CaveWaterWorld *s,const MacroWorld *w,WaterReach *r) {
    r->path_count=0;
    r->joins_main=false;
    if(r->station.source==QLCG_RIVER_STATION_MACRO){
        int cell=r->station.cell;
        while(w->receiver && cell>=0 && cell<w->cell_count && r->path_count<13){
            r->source_path[r->path_count++]=cell;
            cell=w->receiver[cell];
        }
        return;
    }
    if(r->station.source<=0)return;
    const SourceRiverNetwork *n=qlcg_source_network(w,r->station.cell,1);
    remember_inputs(s,n);
    int source=r->station.source-1;float arc=r->station.arc;
    while(source>=0 && r->path_count<13){
        int i=r->path_count++;
        r->source_path[i]=source+1;r->join_arc[i]=arc;
        const SourceRiverEdge *e=edge_from(n,source);
        if(e && e->target_kind==0){r->joins_main=true;r->main_cell=e->target;r->main_arc=(float)e->receiver_arc;}
        if(!e || e->target_kind!=1 || e->target==source)break;
        source=e->target;arc=(float)e->receiver_arc;
    }
    if(n)r->supply=(float)tributaries(n,r->station.source-1,r->station.arc,0);
}
int qlcg_water_reach(CaveWaterWorld *s,const MacroWorld *w,const SurfaceWater *wet,int x,int z) {
    RiverStation station=wet->station;
    if(!station.source)station=(RiverStation){qlcg_world_cell_at_wxz(w,(float)x,(float)z),QLCG_RIVER_STATION_STILL,0};
    station.arc=band(station.arc)*8.f;
    for(int i=0;i<s->reach_count;i++)if(same_reach(s->reaches[i].station,station))return i;
    if(!qlcg_cave_reserve((void**)&s->reaches,&s->reach_cap,s->reach_count+1,sizeof(*s->reaches)))return -1;
    float depth=fmaxf(.12f,fmaxf(wet->depth,wet->channel_depth));
    bool moving=station.source!=QLCG_RIVER_STATION_STILL;
    float width=fmaxf(1,wet->width_m),capacity=.55f*width*depth*(moving?8:fmaxf(4,width));
    WaterReach *r=s->reaches+s->reach_count;
    *r=(WaterReach){.station=station,.supply=moving?wet->discharge:0,.capacity=capacity,.stored=capacity,.x=(float)x,.z=(float)z};
    qlcg_water_route(s,w,r);
    return s->reach_count++;
}
static bool downstream_macro(const MacroWorld *w,int from,int to) {
    for(int i=0;w && w->receiver && i<12 && from>=0 && from<w->cell_count;i++){
        from=w->receiver[from];
        if(from==to)return true;
    }
    return false;
}
static bool feeds(const MacroWorld *w,const WaterReach *a,RiverStation station,bool same) {
    if(a->joins_main && station.source==QLCG_RIVER_STATION_MACRO)
        return station.cell==a->main_cell?station.arc>=a->main_arc:downstream_macro(w,a->main_cell,station.cell);
    if(a->station.source==QLCG_RIVER_STATION_MACRO){
        if(station.source!=QLCG_RIVER_STATION_MACRO)return false;
        if(a->station.cell==station.cell)return same?band(a->station.arc)<=band(station.arc):band(a->station.arc)<band(station.arc);
        for(int i=1;i<a->path_count;i++)if(a->source_path[i]==station.cell)return true;
        return false;
    }
    if(a->station.cell!=station.cell)return false;
    if(a->station.source==station.source){
        if(station.source==QLCG_RIVER_STATION_STILL)return same;
        return same?band(a->station.arc)<=band(station.arc):band(a->station.arc)<band(station.arc);
    }
    for(int i=1;i<a->path_count;i++)if(a->source_path[i]==station.source && a->join_arc[i]<=station.arc)return true;
    return false;
}
static CaveReachWater reach_water(const MacroWorld *w,RiverStation station,float discharge,double diversion) {
    const CaveWaterWorld *s=w?w->cave_water:NULL;
    if(!station.source)return (CaveReachWater){1,1};
    double taken=diversion,remaining=-1;
    for(int i=0;s && i<s->reach_count;i++){
        const WaterReach *r=s->reaches+i;
        if(!feeds(w,r,station,true))continue;
        taken+=r->taken;
        if(same_reach(station,r->station) && !r->spring)remaining=r->stored/r->capacity;
    }
    if(station.source==QLCG_RIVER_STATION_STILL)return remaining>=0?(CaveReachWater){(float)remaining,(float)remaining}:(CaveReachWater){1,1};
    if(fabs(taken)<.00001)return (CaveReachWater){1,remaining>=0?(float)remaining:1};
    double base=fmax(.001,discharge);
    for(int i=0;s && i<s->input_count;i++){
        const CaveRiverInputs *input=s->inputs+i;
        if(input->cell!=station.cell)continue;
        for(int j=0;j<input->count;j++)if(input->branches[j].target==station.source-1 && input->branches[j].join<=station.arc)
            base+=input->branches[j].discharge;
        break;
    }
    float flow=(float)fmax(0,1-taken/base);
    float stage=fminf(1,flow);
    return (CaveReachWater){flow,remaining>=0?fmaxf(stage,(float)remaining):stage};
}
CaveReachWater qlcg_cave_reach_water(const MacroWorld *w,RiverStation station,float discharge) {
    return reach_water(w,station,discharge,0);
}
typedef struct {
    const MacroWorld *world;
    RiverStation station;
    const WaterGraph *active;
    double taken;
} SurfaceDiversion;
static bool passes_port(const SurfaceDiversion *d,const QlcgCaveRiverPort *port) {
    RiverStation station=d->station;
    if(station.source==port->source){
        if(station.cell==port->cell)return station.arc>=port->arc;
        if(port->source==QLCG_RIVER_STATION_MACRO)return downstream_macro(d->world,port->cell,station.cell);
        return false;
    }
    if(port->source<=0 || (station.source!=QLCG_RIVER_STATION_MACRO && station.cell!=port->cell))return false;
    const SourceRiverNetwork *n=qlcg_source_network(d->world,port->cell,1);
    int source=port->source-1;
    for(int k=0;n && k<n->source_count;k++){
        const SourceRiverEdge *e=edge_from(n,source);
        if(!e)break;
        if(e->target_kind==0 && station.source==QLCG_RIVER_STATION_MACRO)
            return e->target==station.cell?station.arc>=e->receiver_arc:downstream_macro(d->world,e->target,station.cell);
        if(e->target_kind!=1)break;
        if(station.source==e->target+1)return station.arc>=e->receiver_arc;
        source=e->target;
    }
    return false;
}
static void diversion_visit(const QlcgCave *c,void *context) {
    SurfaceDiversion *d=context;
    if(c->landform!=CAVE_FORM_RIVER || !passes_port(d,&c->river_intake) || passes_port(d,&c->river_outlet))return;
    if(d->active && qlcg_water_river_index(d->active,c->id)>=0)return;
    d->taken+=c->river_flow;
}
static bool natural_diversions_enabled(const MacroWorld *w) {
    return w->opt.cave_generation && w->cave_geology && !qlcg_cave_is_geology_survey(w);
}
static double natural_diversion_at(const MacroWorld *w,const WaterGraph *active,RiverStation station,float x,float z) {
    if(station.source==QLCG_RIVER_STATION_STILL)return 0;
    SurfaceDiversion d={.world=w,.station=station,.active=active};
    qlcg_cave_visit(w,x-24,z-24,x+24,z+24,false,diversion_visit,&d);
    return d.taken;
}
void qlcg_water_refresh_natural_diversions(CaveWaterWorld *s,const MacroWorld *w) {
    bool enabled=natural_diversions_enabled(w);
    for(int i=0;i<s->reach_count;i++){
        WaterReach *r=s->reaches+i;
        r->natural_diversion=0;
        if(!enabled || r->station.source==QLCG_RIVER_STATION_STILL)continue;
        SurfaceWater wet;
        qlcg_sample_water_reference(w,r->x,r->z,0,&wet,NULL);
        RiverStation station=same_reach(r->station,wet.station)?wet.station:r->station;
        r->natural_diversion=(float)natural_diversion_at(w,&s->graph,station,r->x,r->z);
    }
}
CaveReachWater qlcg_cave_reach_water_at(const MacroWorld *w,RiverStation station,float discharge,float x,float z) {
    if(!w || !station.source)return (CaveReachWater){1,1};
    const WaterGraph *active=w->cave_water?&w->cave_water->graph:NULL;
    double taken=natural_diversions_enabled(w)?natural_diversion_at(w,active,station,x,z):0;
    return reach_water(w,station,discharge,taken);
}
CaveReachWater qlcg_cave_reach_water_in_chunk(const RegionData *c,RiverStation station,float discharge) {
    if(!c || !c->water_world || !station.source)return (CaveReachWater){1,1};
    const MacroWorld *w=c->water_world;
    if(!w->cave_water && !w->planes && (!c->caves || !c->caves->has_river))return (CaveReachWater){1,1};
    double x=c->center_x,z=c->center_z;
    if(qlcg_world_flat(w))w=qlcg_infinite_resolve(w,x,z,&x,&z);
    if(!w)return (CaveReachWater){1,1};
    SurfaceDiversion d={.world=w,.station=station,.active=w->cave_water?&w->cave_water->graph:NULL};
    if(station.source!=QLCG_RIVER_STATION_STILL && c->caves && c->caves->has_river)
        for(int i=0;i<c->caves->count;i++)diversion_visit(c->caves->caves+i,&d);
    return reach_water(w,station,discharge,d.taken);
}
float qlcg_cave_reach_fraction(const MacroWorld *w,RiverStation station,float discharge) {
    return qlcg_cave_reach_water(w,station,discharge).flow;
}
static double aperture(double area,double head){
    return (.24*area)*fmin(1.0,sqrt(fmax(0,head)/.6));
}
static double above(const WaterGraph *g,int basin,double sill) {
    return fmax(0,g->basins[basin].volume-qlcg_water_capacity(g,basin,sill));
}
static double connected_room(WaterGraph *g,int first,double head,double limit,bool fill) {
    double local=fmax(0,qlcg_water_capacity(g,first,head)-g->basins[first].volume);
    if(!g->sill_count || local>=limit || !g->passage){
        double amount=fmin(local,limit);
        if(fill && amount>0){g->basins[first].volume+=amount;qlcg_water_set_level(g,g->basins+first);}
        return amount;
    }
    if(++g->walk==0){for(int i=0;i<g->basin_count;i++)g->basins[i].walk=0;g->walk++;}
    int count=1;double total=0;g->passage[0]=first;g->basins[first].walk=g->walk;
    for(int k=0;k<count && total<limit;k++){
        int idx=g->passage[k];WaterBasin *b=g->basins+idx;
        double amount=fmin(limit-total,fmax(0,qlcg_water_capacity(g,idx,head)-b->volume));
        if(fill && amount>0){b->volume+=amount;qlcg_water_set_level(g,b);}
        total+=amount;
        for(int i=0;i<g->sill_count;i++){
            WaterSill *e=g->sills+i;
            if(head<=e->sill || b->level<e->sill-.001f)continue;
            int other=e->a==idx?e->b:e->b==idx?e->a:-1;
            if(other<0 || g->basins[other].walk==g->walk)continue;
            g->basins[other].walk=g->walk;g->passage[count++]=other;
        }
    }
    return total;
}
static double move_port(WaterGraph *g,WaterPort *p,double volume) {
    WaterBasin *b=g->basins+p->basin;
    if(volume>0)return connected_room(g,p->basin,p->surface,volume,true);
    else volume=-fmin(-volume,above(g,p->basin,fmaxf(p->bed,p->surface)));
    b->volume+=volume;qlcg_water_set_level(g,b);return volume;
}
static double exchange(WaterGraph *g,WaterPort *p,double volume,double dt) {
    double actual=move_port(g,p,volume);
    p->transferred=actual;
    if(p->river){
        WaterRiver *r=g->rivers+p->river-1;
        if(p->outlet)r->outlet-=(float)(actual/dt);
        else r->intake+=(float)(actual/dt);
    }
    return actual;
}
static void pass_sills(WaterGraph *g,double dt) {
    for(int i=0;i<g->sill_count;i++){
        WaterSill *e=g->sills+i;int a=e->a,b=e->b;
        if(g->basins[a].level<g->basins[b].level){int t=a;a=b;b=t;}
        WaterBasin *hi=g->basins+a,*lo=g->basins+b;
        double head=hi->level-fmax(lo->level,e->sill);
        if(head<.0001)continue;
        double send=fmin(above(g,a,e->sill),e->area*sqrt(2*9.81*head)*dt*.6);
        send=fmin(send,fmax(0,qlcg_water_capacity(g,b,hi->level)-lo->volume));
        if(send<=0)continue;
        double low=0,high=send;
        for(int k=0;k<16;k++){
            double v=(low+high)*.5,h0=lo->level,h1=hi->level;
            hi->volume-=v;lo->volume+=v;qlcg_water_set_level(g,hi);qlcg_water_set_level(g,lo);
            bool crossed=hi->level<lo->level;
            hi->volume+=v;lo->volume-=v;hi->level=h1;lo->level=h0;
            if(crossed)high=v;else low=v;
        }
        hi->volume-=low;lo->volume+=low;qlcg_water_set_level(g,hi);qlcg_water_set_level(g,lo);
    }
}
static void flow_step(CaveWaterWorld *s,const MacroWorld *w,double dt,const int *order){
    WaterGraph *g=&s->graph;
    for(int i=0;i<s->reach_count;i++){s->reaches[i].demand=0;s->reaches[i].returned=0;s->reaches[i].taken=0;}
    for(int i=0;i<g->river_count;i++){
        WaterRiver *r=g->rivers+i;
        r->intake=0;r->outlet=0;
        if(!r->spring || r->feed_basin<0)continue;
        WaterBasin *basin=g->basins+r->feed_basin;
        double volume=fmin(r->supply*dt,fmax(0,qlcg_water_capacity(g,r->feed_basin,r->head)-basin->volume));
        basin->volume+=volume;r->intake=(float)(volume/dt);
        qlcg_water_set_level(g,basin);
    }
    for(int i=0;i<g->port_count;i++){
        WaterPort *p=g->ports+i;WaterBasin *b=g->basins+p->basin;
        p->surface=p->level;
        if(p->reach>=0 && !s->reaches[p->reach].spring){
            const WaterReach *r=s->reaches+p->reach;
            float stage=sqrtf(qlcg_clampf(r->stored/r->capacity,0,1));
            p->surface=p->bed+fmaxf((p->level-p->bed)*stage,r->supply>0?fminf(.05f,p->level-p->bed):0);
        }
        double head=p->surface-fmax(p->bed,b->level);
        p->request=0;p->transferred=0;
        if(head>0 && p->reach!=-2 && !p->outlet){
            double volume=aperture(p->area,head)*dt;
            if(p->river)volume=fmin(volume,p->limit*dt);
            p->request=connected_room(g,p->basin,p->surface,volume,false);
        }
        if(b->level>p->surface && (!p->river || p->outlet)){
            double volume=aperture(p->area,b->level-p->surface)*dt;
            if(p->river)volume=fmin(volume,p->limit*dt);
            p->request=-fmin(volume,above(g,p->basin,p->surface));
        }
        if(p->reach<0){exchange(g,p,p->request,dt);continue;}
        WaterReach *r=s->reaches+p->reach;
        if(p->request<0)r->returned-=(float)exchange(g,p,p->request,dt);
        else r->demand+=(float)p->request;
    }
    for(int n=0;n<s->reach_count;n++){
        int i=order[n];WaterReach *r=s->reaches+i;
        double incoming=r->supply-r->natural_diversion;
        for(int k=0;k<n;k++)if(feeds(w,s->reaches+order[k],r->station,false))incoming-=s->reaches[order[k]].taken;
        incoming=fmax(0,incoming);
        double natural=r->spring?g->rivers[r->spring-1].supply:0;
        double initial=r->stored,available=initial+fmax(0,incoming-natural)*dt+r->returned;
        double ratio=r->demand>0?fmin(1,available/r->demand):0,used=0;
        for(int j=0;j<g->port_count;j++){
            WaterPort *p=g->ports+j;
            if(p->reach==i && p->request>0)used+=exchange(g,p,p->request*ratio,dt);
        }
        r->stored=r->spring?0:(float)fmin(r->capacity,fmax(0,available-used));
        double downstream=fmax(0,available-used-r->stored)/dt;
        r->taken=(float)(incoming-downstream);
    }
    for(int i=0;i<g->basin_count;i++){
        WaterBasin *b=g->basins+i;
        if(b->spring<=0)continue;
        b->volume+=fmin(b->spring*dt,fmax(0,qlcg_water_capacity(g,i,b->reference)-b->volume));
        qlcg_water_set_level(g,b);
    }
    pass_sills(g,dt);
}
void qlcg_water_solve(CaveWaterWorld *s,const MacroWorld *w,double dt) {
    int *order=s->reach_count?malloc(s->reach_count*sizeof(int)):NULL;
    if(s->reach_count && !order)return;
    for(int i=0;i<s->reach_count;i++){
        int j=i;
        while(j>0){
            const WaterReach *prev=s->reaches+order[j-1],*r=s->reaches+i;
            if(feeds(w,prev,r->station,false) || (!feeds(w,r,prev->station,false) &&
               (prev->path_count>r->path_count || (prev->path_count==r->path_count && prev->station.arc<=r->station.arc))))break;
            order[j]=order[j-1];j--;
        }
        order[j]=i;
    }
    int steps=(int)fmin(256,ceil(dt/.5));
    for(int k=0;k<steps;k++)flow_step(s,w,dt/steps,order);
    free(order);
}
