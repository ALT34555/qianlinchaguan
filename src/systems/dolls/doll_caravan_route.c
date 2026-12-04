#include "doll_caravan.h"
#include "../world/world_claims.h"
#include "../world/world_delta.h"
#include "../world/model/buildings/editor_buildings.h"
#include "../world/surface_internal.h"
#include <math.h>
#include <stdlib.h>

/* 分段规划，球面经度环绕。 */
enum { FOCUS_NODES=64, DISTANT_NODES=12, SHORTCUTS=4, ROUTE_NODES=1+(4+SHORTCUTS)*FOCUS_NODES };
typedef struct {
    int x,z,parent,depth,distance;
    float height,cost,estimate;
    QlcgTunnelShortcut tunnel;
    unsigned char dir;
    bool visited;
} RouteNode;

static bool dry_ground(const MacroWorld *w,float x,float z,bool detailed,float *h) {
    if (!w->height) {
        *h=0;
        return w->water && !w->water[qlcg_world_cell_at_wxz(w,x,z)];
    }
    float water;
    if (detailed && w->decor_ready)
        qlcg_sample_surface_point(w,x,z,h,&water,NULL,NULL,NULL,NULL,NULL,NULL);
    else qlcg_sample_surface_map(w,x,z,h,&water,NULL,NULL);
    return isfinite(*h) && *h>water+.08f;
}

static bool passage(const MacroWorld *w,int nx,int nz,unsigned dir,bool detailed,float start,float *end) {
    int dx=qlcg_claim_directions[dir][0],dz=qlcg_claim_directions[dir][1];
    float x=(nx+.5f)*CHUNK_SIZE,z=(nz+.5f)*CHUNK_SIZE,mid;
    if (!dry_ground(w,x,z,detailed,end) ||
        !dry_ground(w,x-dx*CHUNK_SIZE*.5f,z-dz*CHUNK_SIZE*.5f,detailed,&mid)) return false;
    return fabsf(mid-start)<=8.f && fabsf(*end-mid)<=8.f;
}

bool qlcg_caravan_passage(const MacroWorld *w,int cx,int cz,unsigned dir,bool detailed) {
    if (dir>=4) return false;
    int nx=cx+qlcg_claim_directions[dir][0],nz=cz+qlcg_claim_directions[dir][1];
    float start,end;
    return qlcg_claims_canonical(w,&nx,nz) &&
        dry_ground(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE,detailed,&start) &&
        passage(w,nx,nz,dir,detailed,start,&end);
}

bool qlcg_camp_footprint(const MacroWorld *w,int cx,int cz,int owner,int tent_style,uint32_t expedition) {
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    const QlcgLot *lot=qlcg_lot_local(w,cx,cz);
    if ((lot && (lot->type!=LOT_LAND || lot->count || lot->parcel_count || lot->has_chair || lot->natural_camp ||
                 lot->flag_phase || lot->extra_x || lot->extra_z)) ||
        qlcg_chd_workbench_count(w,cx,cz) || qlcg_civ_farm_chunk_type(w,cx,cz)) return false;
    for (const QlcgLotEntry *s=w->caravan_sites;s;s=s->next)
        if (s->cx==cx && s->cz==cz && (s->expedition!=expedition || (!expedition && s->faction!=owner))) return false;
    float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE,center;
    if (!dry_ground(w,x,z,true,&center)) return false;
    float half=qlcg_lot_tent_half(tent_style);
    if (half<=0) return false;
    /* 按所选帐院的占地查四角，预留一米边界。 */
    for (int j=-1;j<=1;j+=2) for (int i=-1;i<=1;i+=2) {
        float h;
        if (!dry_ground(w,x+(half+1)*i,z+(half+1)*j,true,&h) || fabsf(h-center)>1.5f) return false;
    }
    return true;
}

bool qlcg_caravan_campsite(const MacroWorld *w,int cx,int cz,int owner,int tent_style) {
    return qlcg_lot_tent_for(tent_style,false) && qlcg_territory_allows_camp(w,cx,cz,owner) &&
        qlcg_camp_footprint(w,cx,cz,owner,tent_style,0);
}

static int longitude_distance(const MacroWorld *w,int x,int gx) {
    int dx=abs(x-gx);
    if (!qlcg_world_flat(w) && w->equator_chunks>0 && dx>w->equator_chunks/2) dx=w->equator_chunks-dx;
    return dx;
}

static int distance(const MacroWorld *w,int x,int z,int gx,int gz) {
    return longitude_distance(w,x,gx)+abs(z-gz);
}

static float route_estimate(const MacroWorld *w,const QlcgCaravan *g,int x,int z,bool choose_site) {
    if (choose_site) return 2.f*distance(w,x,z,g->goal_x,g->goal_z);
    return hypotf((float)longitude_distance(w,x,g->goal_x),(float)(z-g->goal_z));
}

static void add_node(RouteNode *nodes,int *count,const RouteNode *next) {
    int k=0;
    while (k<*count && (nodes[k].x!=next->x || nodes[k].z!=next->z)) k++;
    if (k<*count && (nodes[k].visited || nodes[k].cost<=next->cost)) return;
    if (k==*count) (*count)++;
    nodes[k]=*next;
}

static bool route(const MacroWorld *w,QlcgCaravan *g,bool choose_site,bool detailed,bool surface_only) {
    if (!surface_only && qlcg_caravan_road_route(w,g,choose_site)) return true;
    RouteNode nodes[ROUTE_NODES]={{.x=g->cx,.z=g->cz,.parent=-1,
        .distance=distance(w,g->cx,g->cz,g->goal_x,g->goal_z),
        .estimate=route_estimate(w,g,g->cx,g->cz,choose_site)}};
    int count=1,best=-1,limit=(detailed || surface_only)?FOCUS_NODES:DISTANT_NODES;
    g->cursor=g->length=0;
    if (!dry_ground(w,(g->cx+.5f)*CHUNK_SIZE,(g->cz+.5f)*CHUNK_SIZE,detailed,&nodes[0].height)) return false;
    for (int step=0;step<limit;step++) {
        int at=-1;
        float score=0;
        for (int i=0;i<count;i++) {
            float priority=nodes[i].estimate+nodes[i].cost;
            if (!nodes[i].visited && (at<0 || priority<score)) {at=i;score=priority;}
        }
        if (at<0) break;
        RouteNode *n=nodes+at;
        n->visited=true;
        if (n->depth && (best<0 || n->distance<nodes[best].distance ||
            (n->distance==nodes[best].distance && n->cost<nodes[best].cost))) {
            bool useful=choose_site?distance(w,n->x,n->z,g->cx,g->cz)>=3 &&
                qlcg_caravan_campsite(w,n->x,n->z,g->home_faction,g->tent_style):n->distance<nodes[0].distance;
            if (useful) {best=at;if (!n->distance) break;}
        }
        if (n->depth==CARAVAN_ROUTE_MAX) continue;
        for (unsigned turn=0;turn<4;turn++) {
            unsigned dir=(turn+(g->seed>>24))%4;
            int x=n->x+qlcg_claim_directions[dir][0],z=n->z+qlcg_claim_directions[dir][1];
            if (!qlcg_claims_canonical(w,&x,z)) continue;
            float end;
            if (!passage(w,x,z,dir,detailed,n->height,&end)) continue;
            RouteNode next={.x=x,.z=z,.parent=at,.depth=n->depth+1,
                .distance=distance(w,x,z,g->goal_x,g->goal_z),.height=end,.cost=n->cost+1,.dir=(unsigned char)dir};
            next.estimate=route_estimate(w,g,x,z,choose_site);
            add_node(nodes,&count,&next);
        }
        QlcgTunnelShortcut shortcuts[SHORTCUTS];
        int tunnels=detailed?qlcg_cave_tunnel_shortcuts(w,n->x,n->z,shortcuts,SHORTCUTS):0;
        for (int i=0;i<tunnels;i++) {
            const QlcgTunnelShortcut *t=shortcuts+i;
            float end;
            if (!dry_ground(w,(t->cx+.5f)*CHUNK_SIZE,(t->cz+.5f)*CHUNK_SIZE,detailed,&end)) continue;
            RouteNode next={.x=t->cx,.z=t->cz,.parent=at,.depth=n->depth+1,
                .distance=distance(w,t->cx,t->cz,g->goal_x,g->goal_z),.height=end,
                .cost=n->cost+t->length/CHUNK_SIZE,.tunnel=*t,.dir=CARAVAN_TUNNEL};
            next.estimate=route_estimate(w,g,t->cx,t->cz,choose_site);
            add_node(nodes,&count,&next);
        }
    }
    if (best<0) return false;
    if (choose_site) {g->goal_x=nodes[best].x;g->goal_z=nodes[best].z;}
    g->length=(uint8_t)nodes[best].depth;
    for (int i=g->length-1;i>=0;i--) {
        g->directions[i]=nodes[best].dir;
        if (nodes[best].dir==CARAVAN_TUNNEL) g->tunnels[i]=nodes[best].tunnel;
        best=nodes[best].parent;
    }
    return true;
}

bool qlcg_caravan_route(const MacroWorld *w,QlcgCaravan *g,bool choose_site,bool detailed) {
    return route(w,g,choose_site,detailed,false);
}

bool qlcg_caravan_surface_route(const MacroWorld *w,QlcgCaravan *g) {
    return route(w,g,false,false,true);
}
