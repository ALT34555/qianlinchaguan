#include "ops_caravan.h"
#include "ops_hooks.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/world/surface/world_delta.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/world/surface/surface_sample.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* 分段规划，球面经度环绕。 */
enum { FOCUS_NODES=64, DISTANT_NODES=12, SHORTCUTS=4, ROUTE_NODES=1+(4+SHORTCUTS)*FOCUS_NODES };
typedef struct {
    int x,z,parent,depth,distance;
    float height,cost,estimate;
    QlcgTunnelShortcut tunnel;
    unsigned char dir;
    bool visited;
} RouteNode;
typedef bool (*ChunkGoalFilter)(const MacroWorld *w,int cx,int cz,void *context);

static bool dry_ground(const MacroWorld *w,float x,float z,bool detailed,float *h) {
    return qlcg_surface_sample_dry(w,x,z,.08f,detailed,h);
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
    return abs(qlcg_world_chunk_dx_i(w,x-gx));
}

static int distance(const MacroWorld *w,int x,int z,int gx,int gz) {
    return longitude_distance(w,x,gx)+abs(z-gz);
}

static float route_estimate(const MacroWorld *w,const QlcgChunkRoute *r,int x,int z,bool weighted) {
    if (weighted) return 2.f*distance(w,x,z,r->goal_x,r->goal_z);
    return hypotf((float)longitude_distance(w,x,r->goal_x),(float)(z-r->goal_z));
}

enum { ROUTE_HASH_SIZE=1024 };

static uint32_t route_hash(int x,int z) {
    return ((uint32_t)x*73856093u^(uint32_t)z*19349663u)&(ROUTE_HASH_SIZE-1u);
}

static int find_node(const RouteNode *nodes,const int *table,int x,int z) {
    uint32_t slot=route_hash(x,z);
    while (table[slot]>=0) {
        int idx=table[slot];
        if (nodes[idx].x==x && nodes[idx].z==z) return idx;
        slot=(slot+1u)&(ROUTE_HASH_SIZE-1u);
    }
    return -1;
}

static void heap_sift_up(const RouteNode *nodes,int *heap,int *pos,int hi) {
    int node=heap[hi];
    float prio=nodes[node].estimate+nodes[node].cost;
    while (hi>0) {
        int parent=(hi-1)>>1,pnode=heap[parent];
        if (nodes[pnode].estimate+nodes[pnode].cost<=prio) break;
        heap[hi]=pnode;pos[pnode]=hi;hi=parent;
    }
    heap[hi]=node;pos[node]=hi;
}

static int heap_pop(const RouteNode *nodes,int *heap,int *pos,int *heap_count) {
    int top=heap[0],n=--*heap_count;
    pos[top]=-1;
    if (n>0) {
        int node=heap[n],hi=0;
        float prio=nodes[node].estimate+nodes[node].cost;
        for (;;) {
            int left=2*hi+1,right=left+1,small=left;
            if (left>=n) break;
            if (right<n && nodes[heap[right]].estimate+nodes[heap[right]].cost<
                           nodes[heap[left]].estimate+nodes[heap[left]].cost) small=right;
            if (prio<=nodes[heap[small]].estimate+nodes[heap[small]].cost) break;
            heap[hi]=heap[small];pos[heap[small]]=hi;hi=small;
        }
        heap[hi]=node;pos[node]=hi;
    }
    return top;
}

static void add_node(RouteNode *nodes,int *count,int *table,int *heap,int *pos,int *heap_count,
                     int existing,const RouteNode *next) {
    if (existing>=0) {
        if (nodes[existing].visited || nodes[existing].cost<=next->cost) return;
        nodes[existing]=*next;
        heap_sift_up(nodes,heap,pos,pos[existing]);
        return;
    }
    if (*count>=ROUTE_NODES) return;
    int idx=(*count)++;
    nodes[idx]=*next;
    uint32_t slot=route_hash(next->x,next->z);
    while (table[slot]>=0) slot=(slot+1u)&(ROUTE_HASH_SIZE-1u);
    table[slot]=idx;
    int hi=(*heap_count)++;
    heap[hi]=idx;pos[idx]=hi;
    heap_sift_up(nodes,heap,pos,hi);
}

static bool chunk_surface_plan(const MacroWorld *w,QlcgChunkRoute *r,bool detailed,int limit,
                               int min_goal_dist,ChunkGoalFilter accept,void *context) {
    bool weighted=accept!=NULL;
    RouteNode nodes[ROUTE_NODES]={{.x=r->cx,.z=r->cz,.parent=-1,
        .distance=distance(w,r->cx,r->cz,r->goal_x,r->goal_z),
        .estimate=route_estimate(w,r,r->cx,r->cz,weighted)}};
    int table[ROUTE_HASH_SIZE],heap[ROUTE_NODES],pos[ROUTE_NODES];
    memset(table,-1,sizeof(table));
    table[route_hash(r->cx,r->cz)]=0;
    heap[0]=0;pos[0]=0;
    int count=1,heap_count=1,best=-1;
    r->length=0;
    if (!dry_ground(w,(r->cx+.5f)*CHUNK_SIZE,(r->cz+.5f)*CHUNK_SIZE,detailed,&nodes[0].height)) return false;
    for (int step=0;step<limit && heap_count>0;step++) {
        int at=heap_pop(nodes,heap,pos,&heap_count);
        RouteNode *n=nodes+at;
        n->visited=true;
        if (n->depth && (best<0 || n->distance<nodes[best].distance ||
            (n->distance==nodes[best].distance && n->cost<nodes[best].cost))) {
            bool useful=accept?distance(w,n->x,n->z,r->cx,r->cz)>=min_goal_dist &&
                accept(w,n->x,n->z,context):n->distance<nodes[0].distance;
            if (useful) {best=at;if (!n->distance) break;}
        }
        if (n->depth==CARAVAN_ROUTE_MAX) continue;
        for (unsigned turn=0;turn<4;turn++) {
            unsigned dir=(turn+(r->seed>>24))%4;
            int x=n->x+qlcg_claim_directions[dir][0],z=n->z+qlcg_claim_directions[dir][1];
            if (!qlcg_claims_canonical(w,&x,z)) continue;
            float next_cost=n->cost+1;
            int existing=find_node(nodes,table,x,z);
            if (existing>=0 && (nodes[existing].visited || nodes[existing].cost<=next_cost)) continue;
            float end;
            if (!passage(w,x,z,dir,detailed,n->height,&end)) continue;
            RouteNode next={.x=x,.z=z,.parent=at,.depth=n->depth+1,
                .distance=distance(w,x,z,r->goal_x,r->goal_z),.height=end,.cost=next_cost,.dir=(unsigned char)dir};
            next.estimate=route_estimate(w,r,x,z,weighted);
            add_node(nodes,&count,table,heap,pos,&heap_count,existing,&next);
        }
        QlcgTunnelShortcut shortcuts[SHORTCUTS];
        int tunnels=detailed?qlcg_cave_tunnel_shortcuts(w,n->x,n->z,shortcuts,SHORTCUTS):0;
        for (int i=0;i<tunnels;i++) {
            const QlcgTunnelShortcut *t=shortcuts+i;
            float next_cost=n->cost+t->length/CHUNK_SIZE;
            int existing=find_node(nodes,table,t->cx,t->cz);
            if (existing>=0 && (nodes[existing].visited || nodes[existing].cost<=next_cost)) continue;
            float end;
            if (!dry_ground(w,(t->cx+.5f)*CHUNK_SIZE,(t->cz+.5f)*CHUNK_SIZE,detailed,&end)) continue;
            RouteNode next={.x=t->cx,.z=t->cz,.parent=at,.depth=n->depth+1,
                .distance=distance(w,t->cx,t->cz,r->goal_x,r->goal_z),.height=end,
                .cost=next_cost,.tunnel=*t,.dir=CARAVAN_TUNNEL};
            next.estimate=route_estimate(w,r,t->cx,t->cz,weighted);
            add_node(nodes,&count,table,heap,pos,&heap_count,existing,&next);
        }
    }
    if (best<0) return false;
    if (accept) {r->goal_x=nodes[best].x;r->goal_z=nodes[best].z;}
    r->length=(uint8_t)nodes[best].depth;
    for (int i=r->length-1;i>=0;i--) {
        r->directions[i]=nodes[best].dir;
        if (nodes[best].dir==CARAVAN_TUNNEL) r->tunnels[i]=nodes[best].tunnel;
        best=nodes[best].parent;
    }
    return true;
}

static bool caravan_campsite_ok(const MacroWorld *w,int cx,int cz,void *context) {
    const QlcgCaravan *g=(const QlcgCaravan *)context;
    return qlcg_caravan_campsite(w,cx,cz,g->home_faction,g->tent_style);
}

bool qlcg_caravan_route(const MacroWorld *w,QlcgCaravan *g,bool choose_site,bool detailed) {
    qlcg_ops_register_hooks();
    if (qlcg_caravan_road_route(w,g,choose_site)) return true;
    QlcgChunkRoute plan={.cx=g->cx,.cz=g->cz,.goal_x=g->goal_x,.goal_z=g->goal_z,.seed=g->seed};
    g->cursor=g->length=0;
    if (!chunk_surface_plan(w,&plan,detailed,detailed?FOCUS_NODES:DISTANT_NODES,choose_site?3:0,
                            choose_site?caravan_campsite_ok:NULL,(void *)g)) return false;
    if (choose_site) {g->goal_x=plan.goal_x;g->goal_z=plan.goal_z;}
    g->length=plan.length;
    for (int i=0;i<plan.length;i++) {
        g->directions[i]=plan.directions[i];
        if (plan.directions[i]==CARAVAN_TUNNEL) g->tunnels[i]=plan.tunnels[i];
    }
    return true;
}

bool qlcg_chunk_surface_route(const MacroWorld *w,QlcgChunkRoute *route) {
    if (!w || !route) return false;
    return chunk_surface_plan(w,route,false,FOCUS_NODES,0,NULL,NULL);
}
