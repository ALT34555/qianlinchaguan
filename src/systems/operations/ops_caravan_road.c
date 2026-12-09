#include "ops_caravan.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/road/world_road.h"
#include <math.h>

typedef struct {
    const QlcgCaravan *caravan;
    RoadPoint start;
} CaravanRouteCtx;

static double gap(const MacroWorld *w,RoadPoint p,RoadPoint q) {
    return hypot(qlcg_road_dx(w,p.x,q.x),p.z-q.z);
}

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
    } else {
        g->directions[k]=CARAVAN_ROAD;g->roads[k]=leg;
    }
    g->length++;
    return true;
}

float qlcg_caravan_road_speed(const QlcgCaravan *party,int tier) {
    float speed=qlcg_road_speed(tier);
    return party->wagon && (tier==1 || tier==2)?speed*1.35f:speed;
}

static float caravan_speed(int tier,void *context) {
    const CaravanRouteCtx *ctx=(const CaravanRouteCtx *)context;
    return qlcg_caravan_road_speed(ctx->caravan,tier);
}

static bool caravan_goal_ok(const MacroWorld *w,RoadPoint goal,void *context) {
    const CaravanRouteCtx *ctx=(const CaravanRouteCtx *)context;
    int gx=(int)floor(goal.x/CHUNK_SIZE),gz=(int)floor(goal.z/CHUNK_SIZE);
    return gap(w,ctx->start,goal)>=2.5*CHUNK_SIZE &&
        qlcg_caravan_campsite(w,gx,gz,ctx->caravan->home_faction,ctx->caravan->tent_style);
}

bool qlcg_caravan_road_route(const MacroWorld *w,QlcgCaravan *g,bool choose_site) {
    if(!w || !w->roads || !w->roads->edges_used || !g || (g->cx==g->goal_x && g->cz==g->goal_z)) return false;
    RoadPoint start={(g->cx+.5)*CHUNK_SIZE,(g->cz+.5)*CHUNK_SIZE};
    RoadPoint goal={(g->goal_x+.5)*CHUNK_SIZE,(g->goal_z+.5)*CHUNK_SIZE};
    CaravanRouteCtx ctx={.caravan=g,.start=start};
    RoadRouteRequest req={
        .start=start,
        .goal=goal,
        .entry_radius=CHUNK_SIZE*.72f,
        .exit_radius=CHUNK_SIZE*(choose_site?3.f:.72f),
        .prefer_min_tier=g->wagon?1:0,
        .require_goal=choose_site,
        .speed=caravan_speed,
        .accept_goal=choose_site?caravan_goal_ok:NULL,
        .context=&ctx
    };
    g->cursor=g->length=0;
    RoadLeg legs[CARAVAN_ROUTE_MAX];
    int count=0;
    if(!qlcg_road_route(w,&req,legs,CARAVAN_ROUTE_MAX,&count)) return false;
    for(int i=0;i<count;i++) {
        if(!leg_add(w,g,legs[i])) { g->length=0; return false; }
    }
    if(!g->length) return false;
    /* 避免重上同格收尾支线 */
    int k=g->length-1,gx=g->goal_x,gz=g->goal_z;
    RoadPoint end;
    if(g->directions[k]==CARAVAN_TUNNEL) { gx=g->tunnels[k].cx; gz=g->tunnels[k].cz; }
    else if(qlcg_road_pose(w,g->roads+k,1,&end,NULL)) { gx=(int)floor(end.x/CHUNK_SIZE); gz=(int)floor(end.z/CHUNK_SIZE); }
    if((gx==g->cx && gz==g->cz) || (choose_site && !qlcg_caravan_campsite(w,gx,gz,g->home_faction,g->tent_style))) {
        g->length=0;
        return false;
    }
    if(choose_site) { g->goal_x=gx; g->goal_z=gz; }
    return true;
}
