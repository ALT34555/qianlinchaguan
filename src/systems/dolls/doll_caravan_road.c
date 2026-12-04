#include "doll_caravan.h"
#include "../world/world_road_internal.h"
#include "../world/world_claims.h"
#include <float.h>

typedef struct { int parent,heap;RoadLeg leg;double cost,score;uint32_t epoch;bool seen; } Stop;
struct RoadSearch {
    int capacity;
    uint32_t epoch;
    Stop stops[];
};
typedef struct { Stop *stops;int *heap,count;uint32_t epoch; } Open;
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
    q->heap[i]=last;q->stops[last].heap=i;q->stops[node].heap=-1;q->stops[node].seen=true;return node;
}
static double gap(const MacroWorld *w,RoadPoint p,RoadPoint q) {return hypot(qlcg_road_dx(w,p.x,q.x),p.z-q.z);}
static bool leg_add(const MacroWorld *w,QlcgCaravan *g,RoadLeg leg) {
    if(fabsf(leg.start-leg.end)<.05f) return true;
    if(g->length>=CARAVAN_ROUTE_MAX) return false;
    const RoadEdge *e=w->roads->edges+leg.edge;
    int k=g->length;
    if(e->tunnel) {
        bool reverse=leg.start>leg.end;
        RoadPoint p=w->roads->nodes[reverse?e->b:e->a].p,q=w->roads->nodes[reverse?e->a:e->b].p;
        QlcgTunnelShortcut t={.id=e->tunnel,.cx=(int)floor(q.x/CHUNK_SIZE),.cz=(int)floor(q.z/CHUNK_SIZE),
            .portal=reverse?1:0,.kind=CAVE_KIND_CIV_TUNNEL,.length=e->length,.road=true};
        QlcgCaveVisit path;
        if(!qlcg_cave_tunnel_path(w,(int)floor(p.x/CHUNK_SIZE),(int)floor(p.z/CHUNK_SIZE),&t,&path)) return false;
        t.length=path.length;g->directions[k]=CARAVAN_TUNNEL;g->tunnels[k]=t;
    } else {g->directions[k]=CARAVAN_ROAD;g->roads[k]=leg;}
    g->length++;return true;
}
float qlcg_caravan_road_speed(const QlcgCaravan *party,int tier) {
    float speed=qlcg_road_speed(tier);
    return party->wagon && (tier==1 || tier==2)?speed*1.35f:speed;
}
static int board(const MacroWorld *w,const QlcgCaravan *g,RoadPoint p,float radius,RoadLeg *hit) {
    if(g->wagon && qlcg_road_nearest_tier(w,p,radius,1,hit)>=0) return hit->edge;
    return qlcg_road_nearest(w,p,radius,hit);
}
bool qlcg_caravan_road_route(const MacroWorld *w,QlcgCaravan *g,bool choose_site) {
    if(!w || !w->roads || !w->roads->edges_used || (g->cx==g->goal_x && g->cz==g->goal_z)) return false;
    RoadPoint start={(g->cx+.5)*CHUNK_SIZE,(g->cz+.5)*CHUNK_SIZE},goal={(g->goal_x+.5)*CHUNK_SIZE,(g->goal_z+.5)*CHUNK_SIZE};
    RoadLeg entry,exit;
    if(board(w,g,start,CHUNK_SIZE*.72f,&entry)<0) return false;
    RoadPoint boarded;
    if(!qlcg_road_pose(w,&entry,0,&boarded,NULL) || !qlcg_road_land_line(w,start,boarded,true)) return false;
    bool has_exit=board(w,g,goal,CHUNK_SIZE*(choose_site?3.f:.72f),&exit)>=0;
    RoadNetwork *n=w->roads;
    const RoadEdge *first=n->edges+entry.edge,*last=has_exit?n->edges+exit.edge:NULL;
    if(has_exit && !qlcg_road_pose(w,&exit,0,&goal,NULL)) return false;
    int gx=(int)floor(goal.x/CHUNK_SIZE),gz=(int)floor(goal.z/CHUNK_SIZE);
    if(choose_site && (!has_exit || gap(w,start,goal)<2.5*CHUNK_SIZE || !qlcg_caravan_campsite(w,gx,gz,g->home_faction,g->tent_style))) return false;
    g->cursor=g->length=0;
    double best_cost=DBL_MAX;
    bool direct=last==first;
    if(direct) best_cost=fabs(entry.start-exit.start)/qlcg_caravan_road_speed(g,first->tier);
    double top_speed=qlcg_road_speed(3);
    double best_gap=gap(w,start,goal);int best=-1,finish=-1;
    RoadLeg end_leg={0};
    Open open={0};
    for(int k=0;k<2;k++) {
        int id=k?first->b:first->a;
        RoadLeg leg={entry.edge,entry.start,k?first->length:0};
        double cost=fabs(leg.end-leg.start)/qlcg_caravan_road_speed(g,first->tier);
        double score=cost+gap(w,n->nodes[id].p,goal)/top_speed;
        if(score>=best_cost) continue;
        if(!open.stops && !open_search(n,&open)) return false;
        open.stops[id]=(Stop){.cost=cost,.score=score,.leg=leg,.heap=-1,.parent=-1,.epoch=open.epoch};
        queue(&open,id);
    }
    while(open.count) {
        int at=pop(&open);Stop *s=open.stops+at;
        if(s->score>=best_cost) break;
        double remaining=gap(w,n->nodes[at].p,goal);
        if(remaining+1<best_gap) {best_gap=remaining;best=at;}
        if(last && (at==last->a || at==last->b)) {
            RoadLeg leg={exit.edge,at==last->a?0:last->length,exit.start};
            double cost=s->cost+fabs(leg.end-leg.start)/qlcg_caravan_road_speed(g,last->tier);
            if(cost<best_cost) {best_cost=cost;finish=at;end_leg=leg;direct=false;}
        }
        for(int i=n->nodes[at].first;i>=0;) {
            const RoadEdge *e=n->edges+i;int edge=i;
            bool rev=e->b==at;
            int to=rev?e->a:e->b;i=e->next[rev];
            Stop *next=open.stops+to;
            if(e->retired) continue;
            double cost=s->cost+e->length/(e->tunnel?1.f:qlcg_caravan_road_speed(g,e->tier));
            bool visited=next->epoch==open.epoch;
            if(visited && (next->seen || cost>=next->cost)) continue;
            double score=cost+gap(w,n->nodes[to].p,goal)/top_speed;
            if(score>=best_cost) continue;
            *next=(Stop){.parent=at,.heap=visited?next->heap:-1,.cost=cost,.score=score,.epoch=open.epoch,
                .leg={edge,rev?e->length:0,rev?0:e->length}};
            queue(&open,to);
        }
    }
    bool ok=true;
    if(direct) ok=leg_add(w,g,(RoadLeg){entry.edge,entry.start,exit.start});
    else {
        if(finish<0 && choose_site) ok=false;
        int at=finish>=0?finish:best,used=0;
        while(at>=0) {open.heap[used++]=at;at=open.stops[at].parent;}
        for(int i=used-1;ok && i>=0;i--) ok=leg_add(w,g,open.stops[open.heap[i]].leg);
        if(ok && finish>=0) ok=leg_add(w,g,end_leg);
    }
    if(!ok || !g->length) {g->length=0;return false;}
    /* 避免重上同格收尾支线 */
    int k=g->length-1;RoadPoint end;
    if(g->directions[k]==CARAVAN_TUNNEL) {gx=g->tunnels[k].cx;gz=g->tunnels[k].cz;}
    else if(qlcg_road_pose(w,g->roads+k,1,&end,NULL)) {gx=(int)floor(end.x/CHUNK_SIZE);gz=(int)floor(end.z/CHUNK_SIZE);}
    if((gx==g->cx && gz==g->cz) || (choose_site && !qlcg_caravan_campsite(w,gx,gz,g->home_faction,g->tent_style))) {g->length=0;return false;}
    if(choose_site) {g->goal_x=gx;g->goal_z=gz;}
    return true;
}
