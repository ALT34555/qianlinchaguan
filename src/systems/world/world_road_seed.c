#include "world_road_internal.h"
#include "world_claims.h"
#include "world_lot.h"
#include "world_civ_internal.h"
#include "surface_internal.h"
#include "hydrology/hydrology_river.h"
#include "cave_sites.h"
#include "core/math_util.h"

static RoadPoint street(int cx,int cz) {return (RoadPoint){cx*(double)CHUNK_SIZE+1.5,cz*(double)CHUNK_SIZE+1.5};}
static double separation(const MacroWorld *w,RoadPoint a,RoadPoint b) {
    return hypot(qlcg_road_dx(w,a.x,b.x),b.z-a.z);
}
static bool dry(const MacroWorld *w,RoadPoint p,bool detailed,float *height) {
    p=qlcg_road_canonical(w,p);
    if(!qlcg_road_in_world(w,p)) return false;
    if(!w->height) {
        *height=0;return !w->water || !w->water[qlcg_world_cell_at_wxz(w,(float)p.x,(float)p.z)];
    }
    float water;
    if(detailed && w->decor_ready) qlcg_sample_surface_point(w,(float)p.x,(float)p.z,height,&water,NULL,NULL,NULL,NULL,NULL,NULL);
    else if(detailed) {
        SurfaceMapPoint s;
        qlcg_sample_surface_detail_map(w,p.x,p.z,&s);*height=s.h;water=s.wl;
    } else qlcg_sample_surface_map(w,p.x,p.z,height,&water,NULL,NULL);
    return isfinite(*height) && *height>water+.03f;
}
/* 针对舆图窄河道中心线求交 */
static bool crosses_channel(const MacroWorld *w,int cell,RoadPoint a,double dx,double dz) {
    RiverDetailCandidates rivers;
    if(!qlcg_river_detail_candidates(w,cell,&rivers)) return false;
    RiverMapPoint shape[HYDROLOGY_PATH_POINTS];
    for(int i=0;i<rivers.count;i++) {
        int count=qlcg_river_map_path(w,rivers.edges[i],shape,HYDROLOGY_PATH_POINTS);
        for(int j=1;j<count;j++) {
            double x=qlcg_road_dx(w,a.x,shape[j-1].wx),z=shape[j-1].wz-a.z;
            double sx=qlcg_road_dx(w,shape[j-1].wx,shape[j].wx),sz=shape[j].wz-shape[j-1].wz;
            double det=dx*sz-dz*sx;
            if(fabs(det)<1e-8) continue;
            double t=(x*sz-z*sx)/det,u=(x*dz-z*dx)/det;
            if(t>=0 && t<=1 && u>=0 && u<=1) return true;
        }
    }
    return false;
}
bool qlcg_road_land_line(const MacroWorld *w,RoadPoint a,RoadPoint b,bool local) {
    double dx=qlcg_road_dx(w,a.x,b.x),dz=b.z-a.z,length=hypot(dx,dz);
    if(length<.01) return true;
    double grid=w->columns?w->circumference/w->columns:CHUNK_SIZE;
    double step=local?8:fmax(12,grid/12);
    int steps=(int)ceil(length/step);
    if(steps>8192) return false;
    float last=0;int previous=-1;
    for(int i=0;i<=steps;i++) {
        double t=(double)i/steps;float h;
        RoadPoint sample=qlcg_road_canonical(w,(RoadPoint){a.x+dx*t,a.z+dz*t});
        if(!dry(w,sample,local,&h)) return false;
        if(!local && w->main_river_width && w->receiver && w->neighbors) {
            int cell=qlcg_world_cell_at_wxz(w,(float)sample.x,(float)sample.z);
            if(cell!=previous && crosses_channel(w,cell,a,dx,dz)) return false;
            previous=cell;
        }
        if(i && fabsf(h-last)>2+length/steps*.60) return false;
        last=h;
    }
    return true;
}
static int surface_style(const MacroWorld *w,RoadPoint p,int salt) {
    int cell=qlcg_world_cell_at_wxz(w,(float)p.x,(float)p.z);
    if(w->desert_factor && w->desert_factor[cell]>.55f) return 3;
    if(w->uplift && w->uplift[cell]>.6f) return 2;
    return (qlcg_hash_u32(w->opt.seed^(uint32_t)salt)%5)==0?1:0;
}
static bool joined(const RoadNetwork *n,int a,int b) {
    for(int i=n->nodes[a].first;i>=0;) {
        const RoadEdge *e=n->edges+i;
        if(!e->retired && (e->a==b || e->b==b)) return true;
        i=e->next[e->b==a];
    }
    return false;
}
static bool path(MacroWorld *w,int a,int b,int owner,bool street_route) {
    if(a<0 || b<0) return false;
    RoadNetwork *n=w->roads;
    if(a==b || joined(n,a,b)) return true;
    RoadPoint p=n->nodes[a].p,q=n->nodes[b].p,via[1];
    int style=surface_style(w,p,a),count=0;
    bool near=separation(w,p,q)<CHUNK_SIZE*4;
    if(street_route && fabs(qlcg_road_dx(w,p.x,q.x))>1 && fabs(p.z-q.z)>1) {
        RoadPoint k={q.x,p.z};
        if(qlcg_road_land_line(w,p,k,near) && qlcg_road_land_line(w,k,q,near)) via[count++]=k;
        else {
            k=(RoadPoint){p.x,q.z};
            if(qlcg_road_land_line(w,p,k,near) && qlcg_road_land_line(w,k,q,near)) via[count++]=k;
        }
    }
    if(!count && !qlcg_road_land_line(w,p,q,near)) return true;
    return qlcg_road_link(w,a,b,via,count,owner,0,style,ROAD_NATURAL)>=0;
}
static int nearest_owned(const MacroWorld *w,int owner,RoadPoint p,int skip) {
    RoadNetwork *n=w->roads;double best=INFINITY;int at=-1;
    for(int i=n->owned[owner];i>=0;i=n->nodes[i].next_owned) {
        RoadNode node=n->nodes[i];
        if(i==skip || node.kind==ROAD_LOT || (node.first<0 && node.kind!=ROAD_FLAG)) continue;
        double d=separation(w,node.p,p);
        if(d<best) {best=d;at=i;}
    }
    return at;
}
static int flag_node(MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_road_node(w,street(f->cx,f->cz),ROAD_FLAG,f->id);
}
static bool branch_to(MacroWorld *w,int owner,int id) {
    if(id<0) return false;
    if(w->roads->nodes[id].first>=0) return true;
    int near=nearest_owned(w,owner,w->roads->nodes[id].p,id);
    return near<0 || path(w,near,id,owner,true);
}
static bool lot_lane(MacroWorld *w,const TerritoryFaction *f,int cx,int cz,RoadPoint door) {
    int corner=qlcg_road_node(w,street(cx,cz),ROAD_JUNCTION,f->id);
    if(!branch_to(w,f->id,corner)) return false;
    float h;
    if(!dry(w,door,true,&h)) {
        /* 入口临水时取近处干岸落点 */
        bool found=false;
        for(int r=1;r<=5 && !found;r++) for(int j=0;j<8;j++) {
            double angle=j*.7853981633974483;
            RoadPoint near=qlcg_road_canonical(w,(RoadPoint){door.x+r*cos(angle),door.z+r*sin(angle)});
            if(dry(w,near,true,&h)) {door=near;found=true;break;}
        }
    }
    int entrance=qlcg_road_node(w,door,ROAD_LOT,f->id);
    if(!path(w,corner,entrance,f->id,true)) return false;
    if(w->roads->nodes[entrance].first<0) {
        for(int i=w->roads->owned[f->id];i>=0;i=w->roads->nodes[i].next_owned) {
            RoadNode node=w->roads->nodes[i];
            if(i==corner || node.first<0 || separation(w,node.p,door)>3*CHUNK_SIZE) continue;
            if(!path(w,i,entrance,f->id,true)) return false;
            if(w->roads->nodes[entrance].first>=0) break;
        }
    }
    return true;
}
static bool town_lanes(MacroWorld *w,const TerritoryFaction *f) {
    int flag=flag_node(w,f);if(flag<0) return false;
    for(int i=w->roads->owned[f->id];i>=0;i=w->roads->nodes[i].next_owned)
        if(w->roads->nodes[i].kind==ROAD_VILLAGE && !branch_to(w,f->id,i)) return false;
    size_t count;
    const QlcgChunkClaim *list=qlcg_claims_list(w,&count);
    for(const QlcgChunkClaim *c=qlcg_claims_first(w,f->id);c;c=c->next?list+c->next-1:NULL) {
        const QlcgLot *lot=qlcg_lot_local(w,c->cx,c->cz);
        if(!lot) continue;
        RoadPoint p={(c->cx+.5)*CHUNK_SIZE,(c->cz+.5)*CHUNK_SIZE};
        int door=qlcg_lot_primary_entrance(lot);
        QlcgSettlementPart entry;
        if(door>=0 && qlcg_lot_scene_part(lot->parts,door,&entry)) {p.x+=entry.x;p.z+=entry.z;}
        else if(lot->type==LOT_FLAG) {p.x+=lot->flag_x;p.z+=lot->flag_z+2;}
        else p.z-=10;
        if(!lot_lane(w,f,c->cx,c->cz,p)) return false;
    }
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    for(int i=0;h && i<QLCG_CIV_FARMS;i++) if(h->farms[i].active) {
        int cx=h->farms[i].cx,cz=h->farms[i].cz;
        if(!lot_lane(w,f,cx,cz,(RoadPoint){(cx+.5)*CHUNK_SIZE,cz*CHUNK_SIZE+4})) return false;
    }
    return true;
}
/* 邻旗遇水时沿陆地邻格绕行 */
static bool intercity(MacroWorld *w,int a,int b,int owner) {
    RoadNetwork *n=w->roads;RoadPoint p=n->nodes[a].p,q=n->nodes[b].p;
    if(joined(n,a,b)) return true;
    if(qlcg_road_land_line(w,p,q,false))
        return qlcg_road_link(w,a,b,NULL,0,owner,0,surface_style(w,p,b),ROAD_NATURAL)>=0;
    if(!w->neighbors || !w->water || !w->cell_count) return true;
    int start=qlcg_world_cell_at_wxz(w,(float)p.x,(float)p.z),goal=qlcg_world_cell_at_wxz(w,(float)q.x,(float)q.z);
    if(start==goal) return true;
    int *prev=malloc((size_t)w->cell_count*sizeof(*prev)),*queue=malloc((size_t)w->cell_count*sizeof(*queue));
    if(!prev || !queue) {free(prev);free(queue);return false;}
    memset(prev,-1,(size_t)w->cell_count*sizeof(*prev));prev[start]=start;queue[0]=start;
    int used=1;
    for(int k=0;k<used && prev[goal]<0;k++) for(int j=0;j<8;j++) {
        int id=w->neighbors[queue[k]*8+j];
        if(id<0 || prev[id]>=0 || w->water[id]) continue;
        prev[id]=queue[k];queue[used++]=id;
    }
    int steps=0;
    if(prev[goal]>=0) for(int id=goal;;id=prev[id]) {queue[steps++]=id;if(id==start) break;}
    RoadPoint *route=steps?malloc((size_t)(steps+2)*sizeof(*route)):NULL;
    bool ok=!steps || route;int used_points=1;
    if(route) {
        route[0]=p;
        for(int j=steps-1;j>=0;j--) {
            float x,z;qlcg_world_cell_center(w,queue[j],&x,&z);
            RoadPoint mid={x,z};
            if(separation(w,route[used_points-1],mid)>1 && separation(w,mid,q)>1) route[used_points++]=mid;
        }
        route[used_points++]=q;
        bool land=true;
        for(int j=1;j<used_points && land;j++) land=qlcg_road_land_line(w,route[j-1],route[j],false);
        if(land) for(int j=1;j<used_points && ok;j++) {
            int to=j==used_points-1?b:qlcg_road_node(w,route[j],ROAD_PASS,owner);
            if(to<0) ok=false;
            else if(a!=to && !joined(n,a,to)) ok=qlcg_road_link(w,a,to,NULL,0,owner,0,surface_style(w,route[j],j),ROAD_NATURAL)>=0;
            a=to;
        }
    }
    free(prev);free(queue);free(route);return ok;
}
typedef struct {MacroWorld *w;int owner;RoadPoint center,best;double distance;} MineSearch;
static void mine_mouth(const QlcgCave *c,void *context) {
    MineSearch *s=context;
    bool ore=false;
    for(int i=0;i<c->seg_count;i++) if(c->segs[i].ore_count) {ore=true;break;}
    if(!ore) return;
    for(int i=0;i<c->portal_count;i++) {
        RoadPoint p={c->portal_x[i],c->portal_z[i]};
        double d=separation(s->w,s->center,p);
        if(d<s->distance) {s->best=p;s->distance=d;}
    }
}
static bool local_sites(MacroWorld *w,const TerritoryFaction *f) {
    RoadPoint center={f->wx,f->wz};
    if(w->opt.cave_generation && w->cave_geology) {
        MineSearch search={w,f->id,center,{0},256};
        qlcg_cave_visit(w,center.x-256,center.z-256,center.x+256,center.z+256,false,mine_mouth,&search);
        if(search.distance<256 && !branch_to(w,f->id,qlcg_road_node(w,search.best,ROAD_MINE,f->id))) return false;
    }
    if(!w->height || !w->water) return true;
    /* 路端停在采样岸线前干岸处 */
    RoadPoint last[8];bool done[8]={0};float h;
    if(!dry(w,center,true,&h)) return true;
    for(int j=0;j<8;j++) last[j]=center;
    for(int radius=32;radius<=8192;radius=radius<128?radius+32:radius*2) for(int j=0;j<8;j++) {
        if(done[j]) continue;
        double angle=j*.7853981633974483;
        RoadPoint p=qlcg_road_canonical(w,(RoadPoint){center.x+cos(angle)*radius,center.z+sin(angle)*radius});
        if(!qlcg_road_in_world(w,p)) {done[j]=true;continue;}
        if(dry(w,p,true,&h)) {last[j]=p;continue;}
        done[j]=true;
        RoadPoint bank=last[j],wet=p;
        while(separation(w,bank,wet)>.45) {
            RoadPoint m=qlcg_road_canonical(w,(RoadPoint){bank.x+.5*qlcg_road_dx(w,bank.x,wet.x),(bank.z+wet.z)*.5});
            if(dry(w,m,true,&h)) bank=m;else wet=m;
        }
        bank=qlcg_road_canonical(w,(RoadPoint){bank.x-cos(angle)*.65,bank.z-sin(angle)*.65});
        int from=nearest_owned(w,f->id,bank,-1);
        if(from<0 || !qlcg_road_land_line(w,w->roads->nodes[from].p,bank,true)) continue;
        int port=qlcg_road_node(w,bank,ROAD_PORT,f->id);
        return path(w,from,port,f->id,false);
    }
    return true;
}
bool qlcg_road_seed_town(MacroWorld *w,const TerritoryFaction *f) {
    if(!f->active || !w->opt.artificial_enabled) return true;
    int old_edges=w->roads?w->roads->edges_used:0;
    if(!town_lanes(w,f) || !local_sites(w,f)) return false;
    int a=flag_node(w,f),nearest[3]={-1,-1,-1};double distances[3]={INFINITY,INFINITY,INFINITY};
    for(int i=0;i<w->faction_count;i++) {
        if(i==f->id || !w->factions[i].active) continue;
        int b=qlcg_road_find_node(w,street(w->factions[i].cx,w->factions[i].cz));
        if(b<0 || w->roads->nodes[b].kind!=ROAD_FLAG) continue;
        double d=separation(w,w->roads->nodes[a].p,w->roads->nodes[b].p);
        for(int j=0;j<3;j++) if(d<distances[j]) {
            for(int k=2;k>j;k--) {nearest[k]=nearest[k-1];distances[k]=distances[k-1];}
            nearest[j]=b;distances[j]=d;break;
        }
    }
    for(int j=0;j<3 && nearest[j]>=0;j++) {
        int before=w->roads->edges_used;
        if(!intercity(w,a,nearest[j],f->id)) return false;
        if(w->roads->edges_used>before || joined(w->roads,a,nearest[j])) break;
    }
    if(w->decor_ready) for(int i=old_edges;i<w->roads->edges_used;i++) qlcg_road_changed(w,i);
    return true;
}
bool qlcg_road_seed(MacroWorld *w) {
    for(int i=0;i<w->faction_count;i++) if(!qlcg_road_seed_town(w,w->factions+i)) return false;
    return true;
}
bool qlcg_road_ai_build(MacroWorld *w,const TerritoryFaction *f,int day) {
    if(!w->roads || (unsigned)f->id>=MAX_FACTIONS) return false;
    RoadNetwork *n=w->roads;int best[3]={-1,-1,-1};double rank[3]={0};
    for(int i=n->owned[f->id];i>=0;i=n->nodes[i].next_owned) {
        for(int j=n->nodes[i].first;j>=0;) {
            const RoadEdge *e=n->edges+j;int id=j;
            j=e->next[e->b==i];
            if(e->a!=i || e->retired || e->tunnel || e->faction!=f->id || e->tier>=3) continue;
            if(e->tier && f->era<QLCG_CIV_MODERN) continue;
            double score=(n->nodes[e->b].kind==ROAD_LOT?1.:3.)/(1.+e->length/128.)*
                (1.+(qlcg_hash_u32((unsigned)id^(unsigned)day)&255)/1024.);
            if(score>rank[e->tier]) {rank[e->tier]=score;best[e->tier]=id;}
        }
    }
    for(int t=2;t>=0;t--) if(best[t]>=0 && qlcg_road_upgrade(w,best[t],f,t+1,(unsigned)best[t]%4)) return true;
    return false;
}
void qlcg_road_attach_tunnel(MacroWorld *w,unsigned id,const CaveRoute *r) {
    if(!r || r->count<2) return;
    RoadPoint via[CAVE_ROUTE_POINTS];
    for(int i=0;i<r->count;i++) via[i]=qlcg_road_canonical(w,(RoadPoint){r->points[i].x,r->points[i].z});
    int before=w->roads?w->roads->edges_used:0;
    int ends[2],owner=-1;double distance=2048;
    for(int i=0;i<w->faction_count;i++) if(w->factions[i].active) {
        double d=separation(w,via[0],(RoadPoint){w->factions[i].wx,w->factions[i].wz});
        if(d<distance) {distance=d;owner=i;}
    }
    for(int j=0;j<2;j++) {
        RoadPoint p=via[j?r->count-1:0];
        ends[j]=qlcg_road_portal(w,p,owner);
        if(ends[j]>=0 && owner>=0) branch_to(w,owner,ends[j]);
    }
    int e=qlcg_road_link(w,ends[0],ends[1],via+1,r->count-2,owner,0,2,ROAD_BUILT);
    if(e>=0) w->roads->edges[e].tunnel=id;
    if(w->roads) for(int j=before;j<w->roads->edges_used;j++) if(!w->roads->edges[j].tunnel) qlcg_road_changed(w,j);
}
void qlcg_road_detach_tunnel(MacroWorld *w,unsigned id) {
    if(w->roads) for(int i=0;i<w->roads->edges_used;i++)
        if(w->roads->edges[i].tunnel==id) qlcg_road_remove(w,i);
}
