#include "world_road_internal.h"
#include "systems/world/world_coords.h"
#include "systems/world/surface/world_surface_dirty.h"
#include "core/math_util.h"

bool qlcg_road_reserve(void **items,int *capacity,int need,size_t stride) {
    if(need<0 || need>ROAD_RECORD_LIMIT) return false;
    if(need<=*capacity) return true;
    int n=*capacity?*capacity*2:32;
    if(n<need) n=need;
    if(n>ROAD_RECORD_LIMIT) n=ROAD_RECORD_LIMIT;
    void *p=realloc(*items,(size_t)n*stride);
    if(!p) return false;
    *items=p;*capacity=n;return true;
}
RoadNetwork *qlcg_road_network(MacroWorld *w) {
    if(!w->roads) {
        w->roads=calloc(1,sizeof(*w->roads));
        if(w->roads) memset(w->roads->owned,-1,sizeof(w->roads->owned));
    }
    return w->roads;
}
double qlcg_road_dx(const MacroWorld *w,double from,double to) {
    return qlcg_world_dx_d(w,to-from);
}
RoadPoint qlcg_road_canonical(const MacroWorld *w,RoadPoint p) {
    p.x=qlcg_world_wrap_x_d(w,p.x);
    return p;
}
bool qlcg_road_in_world(const MacroWorld *w,RoadPoint p) {
    double half=w->circumference*.5,depth=qlcg_world_depth(w)*.5;
    return isfinite(p.x) && isfinite(p.z) && p.x>=-half && p.x<half && p.z>=-depth && p.z<depth;
}
float qlcg_road_width(int tier) {
    static const float width[]={2.8f,5.4f,7.f,3.6f};
    return (unsigned)tier<4?width[tier]:0;
}
float qlcg_road_speed(int tier) {
    static const float speed[]={1.2f,1.65f,2.6f,7.f};
    return (unsigned)tier<4?speed[tier]:1.f;
}
static unsigned node_slot(const RoadNetwork *n,RoadPoint p) {
    unsigned h=qlcg_hash_u32((uint32_t)(int64_t)llround(p.x*4)^qlcg_hash_u32((uint32_t)(int64_t)llround(p.z*4)));
    unsigned mask=(unsigned)n->node_slots-1;
    for(h&=mask;n->node_table[h];h=(h+1)&mask) {
        RoadPoint q=n->nodes[n->node_table[h]-1].p;
        if(p.x==q.x && p.z==q.z) break;
    }
    return h;
}
static RoadPoint snap(const MacroWorld *w,RoadPoint p) {
    return qlcg_road_canonical(w,(RoadPoint){round(p.x*4)*.25,round(p.z*4)*.25});
}
int qlcg_road_find_node(const MacroWorld *w,RoadPoint p) {
    const RoadNetwork *n=w->roads;
    return n && n->node_slots?n->node_table[node_slot(n,snap(w,p))]-1:-1;
}
int qlcg_road_node(MacroWorld *w,RoadPoint p,int kind,int faction) {
    if(!w || kind<ROAD_JUNCTION || kind>ROAD_PASS || faction< -1 || faction>=MAX_FACTIONS) return -1;
    p=snap(w,p);
    if(!qlcg_road_in_world(w,p)) return -1;
    RoadNetwork *n=qlcg_road_network(w);
    if(!n) return -1;
    if(n->nodes_used*2>=n->node_slots) {
        int slots=n->node_slots?n->node_slots*2:64;
        int *table=calloc((size_t)slots,sizeof(*table));
        if(!table) return -1;
        free(n->node_table);n->node_table=table;n->node_slots=slots;
        for(int i=0;i<n->nodes_used;i++) table[node_slot(n,n->nodes[i].p)]=i+1;
    }
    unsigned key=node_slot(n,p);
    int existing=n->node_table[key]-1;
    if(existing>=0) {
        if(n->nodes[existing].kind==ROAD_JUNCTION) n->nodes[existing].kind=(uint8_t)kind;
        return existing;
    }
    if(!qlcg_road_reserve((void**)&n->nodes,&n->node_cap,n->nodes_used+1,sizeof(*n->nodes))) return -1;
    int id=n->nodes_used++;
    n->nodes[id]=(RoadNode){.p=p,.kind=(uint8_t)kind,.faction=faction,.first=-1,.next_owned=-1};
    if(faction>=0) {n->nodes[id].next_owned=n->owned[faction];n->owned[faction]=id;}
    n->node_table[key]=id+1;
    return id;
}
RoadPoint qlcg_road_point(const RoadNetwork *n,const RoadEdge *e,int i) {
    return i==0?n->nodes[e->a].p:i==e->count+1?n->nodes[e->b].p:n->points[e->first+i-1];
}
void qlcg_road_connect(RoadNetwork *n,int id) {
    RoadEdge *e=n->edges+id;
    e->next[0]=n->nodes[e->a].first;e->next[1]=n->nodes[e->b].first;
    n->nodes[e->a].first=n->nodes[e->b].first=id;
}
int qlcg_road_link(MacroWorld *w,int a,int b,const RoadPoint *via,int count,int faction,int tier,int style,int origin) {
    RoadNetwork *n=w->roads;
    if(!n || a<0 || a>=n->nodes_used || b<0 || b>=n->nodes_used || a==b || count<0 ||
       count>ROAD_CONTROLS-2 || (count && !via) || (unsigned)tier>3 || (unsigned)style>3 ||
       (unsigned)origin>ROAD_TEST || faction< -1 || faction>=MAX_FACTIONS) return -1;
    double length=0;RoadPoint p=n->nodes[a].p;
    for(int i=0;i<=count;i++) {
        RoadPoint q=i<count?via[i]:n->nodes[b].p;
        if(!qlcg_road_in_world(w,q)) return -1;
        double d=hypot(qlcg_road_dx(w,p.x,q.x),q.z-p.z);
        if(d<.01) return -1;
        length+=d;p=q;
    }
    if(!qlcg_road_reserve((void**)&n->edges,&n->edge_cap,n->edges_used+1,sizeof(*n->edges)) ||
       !qlcg_road_reserve((void**)&n->points,&n->point_cap,n->points_used+count,sizeof(*n->points))) return -1;
    int id=n->edges_used++;
    n->edges[id]=(RoadEdge){.a=a,.b=b,.first=n->points_used,.count=count,.faction=faction,.tier=(uint8_t)tier,
        .style=(uint8_t)style,.origin=(uint8_t)origin,.length=(float)length};
    if(count) memcpy(n->points+n->points_used,via,(size_t)count*sizeof(*via));
    n->points_used+=count;qlcg_road_connect(n,id);qlcg_road_invalidate(w);
    return id;
}
bool qlcg_road_pose(const MacroWorld *w,const RoadLeg *leg,float t,RoadPoint *p,float *yaw) {
    RoadNetwork *n=w?w->roads:NULL;
    if(!n || (unsigned)leg->edge>=(unsigned)n->edges_used) return false;
    const RoadEdge *e=n->edges+leg->edge;
    if(e->retired || e->tunnel) return false;
    double along=leg->start+(leg->end-leg->start)*fmin(1,fmax(0,t));
    RoadPoint a=n->nodes[e->a].p;
    for(int i=1;i<=e->count+1;i++) {
        RoadPoint b=qlcg_road_point(n,e,i);
        double dx=qlcg_road_dx(w,a.x,b.x),dz=b.z-a.z,d=hypot(dx,dz);
        if(along<=d || i==e->count+1) {
            double f=fmin(1,fmax(0,along/d));
            *p=qlcg_road_canonical(w,(RoadPoint){a.x+f*dx,a.z+f*dz});
            if(yaw) *yaw=(float)atan2(leg->end>=leg->start?dx:-dx,leg->end>=leg->start?dz:-dz);
            return true;
        }
        along-=d;a=b;
    }
    return false;
}
void qlcg_road_invalidate(MacroWorld *w) {
    if(w && w->roads) {qlcg_road_index_free(w->roads);w->roads->revision++;}
}
void qlcg_road_changed(MacroWorld *w,int edge) {
    const RoadEdge *e=w->roads->edges+edge;
    RoadPoint a=w->roads->nodes[e->a].p;
    for(int i=1;i<=e->count+1;i++) {
        RoadPoint b=qlcg_road_point(w->roads,e,i);
        qlcg_world_tunnel_dirty(w,a.x,a.z,a.x+qlcg_road_dx(w,a.x,b.x),b.z,8);
        a=b;
    }
}
void qlcg_road_transfer_faction(MacroWorld *w,int from_faction,int to_faction) {
    if(!w || !w->roads) return;
    RoadNetwork *n=w->roads;
    for(int i=0;i<n->edges_used;i++)
        if(n->edges[i].faction==from_faction) n->edges[i].faction=to_faction;
}
bool qlcg_road_remove(MacroWorld *w,int edge) {
    if(!w || !w->roads || (unsigned)edge>=(unsigned)w->roads->edges_used || w->roads->edges[edge].retired) return false;
    w->roads->edges[edge].retired=true;qlcg_road_changed(w,edge);qlcg_road_invalidate(w);return true;
}
void qlcg_road_dispose(RoadNetwork *n) {
    if(n) {
        qlcg_road_index_free(n);
        free(n->route_search);free(n->nodes);free(n->edges);free(n->points);free(n->node_table);free(n);
    }
}
void qlcg_road_free(MacroWorld *w) {
    qlcg_road_dispose(w->roads);w->roads=NULL;
}
