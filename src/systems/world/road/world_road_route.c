#include "world_road_internal.h"
#include <float.h>

typedef struct { int parent,heap; RoadLeg leg; double cost,score; uint32_t epoch; bool seen; } Stop;
struct RoadSearch {
    int capacity;
    uint32_t epoch;
    Stop stops[];
};
typedef struct { Stop *stops; int *heap,count; uint32_t epoch; } Open;

static bool open_search(RoadNetwork *n,Open *open) {
    struct RoadSearch *s=n->route_search;
    if(!s || s->capacity<n->nodes_used) {
        int capacity=s?s->capacity:64;
        while(capacity<n->nodes_used) capacity*=2;
        struct RoadSearch *grown=calloc(1,sizeof(*grown)+(size_t)capacity*(sizeof(Stop)+sizeof(int)));
        if(!grown) return false;
        free(s);n->route_search=s=grown;s->capacity=capacity;
    }
    if(!++s->epoch) {
        memset(s->stops,0,(size_t)s->capacity*sizeof(*s->stops));
        s->epoch=1;
    }
    *open=(Open){.stops=s->stops,.heap=(int *)(s->stops+s->capacity),.epoch=s->epoch};
    return true;
}

static void queue(Open *q,int node) {
    int at=q->stops[node].heap;
    if(at<0) at=q->count++;
    while(at) {
        int up=(at-1)/2,other=q->heap[up];
        if(q->stops[other].score<=q->stops[node].score) break;
        q->heap[at]=other;q->stops[other].heap=at;at=up;
    }
    q->heap[at]=node;q->stops[node].heap=at;
}

static int pop(Open *q) {
    int node=q->heap[0],last=q->heap[--q->count],i=0;
    while(2*i+1<q->count) {
        int child=2*i+1;
        if(child+1<q->count && q->stops[q->heap[child+1]].score<q->stops[q->heap[child]].score) child++;
        if(q->stops[last].score<=q->stops[q->heap[child]].score) break;
        q->heap[i]=q->heap[child];q->stops[q->heap[i]].heap=i;i=child;
    }
    q->heap[i]=last;q->stops[last].heap=i;q->stops[node].heap=-1;q->stops[node].seen=true;
    return node;
}

static double gap(const MacroWorld *w,RoadPoint p,RoadPoint q) {
    return hypot(qlcg_road_dx(w,p.x,q.x),p.z-q.z);
}

static float edge_speed(const RoadRouteRequest *req,int tier) {
    return req->speed?req->speed(tier,req->context):qlcg_road_speed(tier);
}

static int board_edge(const MacroWorld *w,RoadPoint p,float radius,int prefer_min_tier,RoadLeg *hit) {
    if(prefer_min_tier>0 && qlcg_road_nearest_tier(w,p,radius,prefer_min_tier,hit)>=0) return hit->edge;
    return qlcg_road_nearest(w,p,radius,hit);
}

static bool push_leg(RoadLeg *legs,int *count,int max_legs,RoadLeg leg) {
    if(fabsf(leg.start-leg.end)<.05f) return true;
    if(*count>=max_legs) return false;
    legs[(*count)++]=leg;
    return true;
}

bool qlcg_road_route(const MacroWorld *w,const RoadRouteRequest *req,RoadLeg *legs,int max_legs,int *leg_count) {
    if(leg_count) *leg_count=0;
    if(!w || !w->roads || !w->roads->edges_used || !req || !legs || max_legs<=0) return false;
    RoadPoint start=req->start,goal=req->goal;
    RoadLeg entry={0},exit={0};
    if(board_edge(w,start,req->entry_radius,req->prefer_min_tier,&entry)<0) return false;
    RoadPoint boarded;
    if(!qlcg_road_pose(w,&entry,0,&boarded,NULL) || !qlcg_road_land_line(w,start,boarded,true)) return false;
    bool has_exit=board_edge(w,goal,req->exit_radius,req->prefer_min_tier,&exit)>=0;
    RoadNetwork *n=w->roads;
    const RoadEdge *first=n->edges+entry.edge,*last=has_exit?n->edges+exit.edge:NULL;
    if(has_exit && !qlcg_road_pose(w,&exit,0,&goal,NULL)) return false;
    if(req->require_goal && (!has_exit || (req->accept_goal && !req->accept_goal(w,goal,req->context)))) return false;
    double best_cost=DBL_MAX;
    bool direct=last==first;
    if(direct) best_cost=fabs(entry.start-exit.start)/edge_speed(req,first->tier);
    double top_speed=qlcg_road_speed(3),best_gap=gap(w,start,goal);
    int best=-1,finish=-1;
    RoadLeg end_leg={0};
    Open open={0};
    for(int k=0;k<2;k++) {
        int id=k?first->b:first->a;
        RoadLeg leg={entry.edge,entry.start,k?first->length:0};
        double cost=fabs(leg.end-leg.start)/edge_speed(req,first->tier);
        double score=cost+gap(w,n->nodes[id].p,goal)/top_speed;
        if(score>=best_cost) continue;
        if(!open.stops && !open_search(n,&open)) return false;
        open.stops[id]=(Stop){.cost=cost,.score=score,.leg=leg,.heap=-1,.parent=-1,.epoch=open.epoch};
        queue(&open,id);
    }
    while(open.count) {
        int at=pop(&open);
        Stop *s=open.stops+at;
        if(s->score>=best_cost) break;
        double remaining=gap(w,n->nodes[at].p,goal);
        if(remaining+1<best_gap) { best_gap=remaining; best=at; }
        if(last && (at==last->a || at==last->b)) {
            RoadLeg leg={exit.edge,at==last->a?0:last->length,exit.start};
            double cost=s->cost+fabs(leg.end-leg.start)/edge_speed(req,last->tier);
            if(cost<best_cost) { best_cost=cost; finish=at; end_leg=leg; direct=false; }
        }
        for(int i=n->nodes[at].first;i>=0;) {
            const RoadEdge *e=n->edges+i;
            int edge=i;
            bool rev=e->b==at;
            int to=rev?e->a:e->b;
            i=e->next[rev];
            Stop *next=open.stops+to;
            if(e->retired) continue;
            double cost=s->cost+e->length/(e->tunnel?1.f:edge_speed(req,e->tier));
            bool visited=next->epoch==open.epoch;
            if(visited && (next->seen || cost>=next->cost)) continue;
            double score=cost+gap(w,n->nodes[to].p,goal)/top_speed;
            if(score>=best_cost) continue;
            *next=(Stop){.parent=at,.heap=visited?next->heap:-1,.cost=cost,.score=score,.epoch=open.epoch,
                .leg={edge,rev?e->length:0,rev?0:e->length}};
            queue(&open,to);
        }
    }
    int count=0;
    bool ok=true;
    if(direct) ok=push_leg(legs,&count,max_legs,(RoadLeg){entry.edge,entry.start,exit.start});
    else {
        if(finish<0 && req->require_goal) ok=false;
        int at=finish>=0?finish:best,used=0;
        while(at>=0) { open.heap[used++]=at; at=open.stops[at].parent; }
        for(int i=used-1;ok && i>=0;i--) ok=push_leg(legs,&count,max_legs,open.stops[open.heap[i]].leg);
        if(ok && finish>=0) ok=push_leg(legs,&count,max_legs,end_leg);
    }
    if(!ok || !count) return false;
    if(leg_count) *leg_count=count;
    return true;
}
