#include "world_road_seed_internal.h"
#include "systems/world/world_gen_progress.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/surface/surface_sample.h"
#include "systems/world/surface/surface_coast.h"
#include "systems/world/surface/surface_macro.h"
#include "systems/world/surface/surface_worker.h"
#include "core/frame_workers.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/hydrology/hydrology_oxbow.h"
#include "systems/world/hydrology/hydrology_cave_source.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/caves/cave_sites.h"
#include "core/math_util.h"
#include "core/sync_util.h"
#include <stdlib.h>
#include <string.h>


static RoadPoint street(int cx,int cz) {return (RoadPoint){cx*(double)CHUNK_SIZE+1.5,cz*(double)CHUNK_SIZE+1.5};}
static double separation(const MacroWorld *w,RoadPoint a,RoadPoint b) {
    return hypot(qlcg_road_dx(w,a.x,b.x),b.z-a.z);
}
static bool dry_ctx(const MacroWorld *w,RoadSeedCtx *ctx,RoadPoint p,bool detailed,float *height) {
    p=qlcg_road_canonical(w,p);
    if(!qlcg_road_in_world(w,p)) return false;
    if(!w->height) {
        *height=0;return !w->water || !w->water[qlcg_world_cell_at_wxz(w,(float)p.x,(float)p.z)];
    }
    DryCacheSlot *slot=NULL;uint64_t bx=0,bz=0;
    if(ctx && ctx->dry_cache) {
        memcpy(&bx,&p.x,8); memcpy(&bz,&p.z,8);
        unsigned idx=qlcg_hash_u32((uint32_t)bx^(uint32_t)(bx>>32)^qlcg_hash_u32((uint32_t)bz^(uint32_t)(bz>>32))^(uint32_t)detailed)&DRY_CACHE_MASK;
        slot=ctx->dry_cache+idx;
        if(slot->gen==ctx->dry_gen && slot->bx==bx && slot->bz==bz && slot->detailed==(uint8_t)detailed) {
            *height=slot->h; return slot->ok!=0;
        }
    }
    float water;
    if(detailed && w->decor_ready) qlcg_sample_surface_point(w,(float)p.x,(float)p.z,height,&water,NULL,NULL,NULL,NULL,NULL,NULL);
    else if(detailed && !w->decor_ready && ctx && ctx->cell_flags && !w->chunk_deltas) {
        float wx=(float)p.x,wz=(float)p.z;
        int cell=qlcg_world_cell_at_wxz(w,wx,wz);
        SurfaceMacroContext mc=qlcg_macro_context(w,wx,wz);
        bool sea_may=w->water[cell]==1 || w->water[mc.a]==1 || w->water[mc.b]==1 || w->water[mc.c]==1 || w->water[mc.d]==1;
        if(!ctx->cell_flags[cell] && !sea_may && qlcg_source_network(w,cell,0)==NULL) {
            *height=(float)qlcg_natural_detail_coast_context(w,wx,wz,&mc,NULL);
            water=-1e9f;
        } else {
            SurfaceMapPoint s;
            qlcg_sample_surface_detail_map(w,p.x,p.z,&s);*height=s.h;water=s.wl;
        }
    } else if(detailed) {
        SurfaceMapPoint s;
        qlcg_sample_surface_detail_map(w,p.x,p.z,&s);*height=s.h;water=s.wl;
    } else qlcg_sample_surface_map(w,p.x,p.z,height,&water,NULL,NULL);
    bool ok=isfinite(*height) && *height>water+.03f;
    if(slot) { slot->bx=bx; slot->bz=bz; slot->gen=ctx->dry_gen; slot->h=*height; slot->detailed=(uint8_t)detailed; slot->ok=(uint8_t)ok; }
    return ok;
}
static bool fast_dry_no_h_cells(const MacroWorld *w,RoadSeedCtx *ctx,const uint8_t *cell_flags,RoadPoint p) {
    p=qlcg_road_canonical(w,p);
    if(!qlcg_road_in_world(w,p)) return false;
    if(cell_flags && w->height && w->water && !w->decor_ready && !w->chunk_deltas) {
        float wx=(float)p.x,wz=(float)p.z;
        int cell=qlcg_world_cell_at_wxz(w,wx,wz);
        uint8_t fl=cell_flags[cell];
        SurfaceMacroContext mc=qlcg_macro_context(w,wx,wz);
        bool sea_may=w->water[cell]==1 || w->water[mc.a]==1 || w->water[mc.b]==1 || w->water[mc.c]==1 || w->water[mc.d]==1;
        if(sea_may) goto slow;
        if(fl&CELL_RISK_OXBOW) goto slow;
        if(qlcg_source_network(w,cell,0)!=NULL) goto slow;
        if(fl&CELL_RISK_LAKE) {
            LakeShoreField lf=qlcg_lake_field(w,wx,wz);
            if(lf.lake && lf.d<0.0f) goto slow;
        }
        if(fl&CELL_RISK_RIVER) {
            RiverDetailCandidates list;
            if(!qlcg_river_detail_candidates(w,cell,&list)) goto slow;
            if(list.count>0 && qlcg_river_detail_gate(w,&list,wx,wz,NULL)<1.0) goto slow;
        }
        return true;
    }
slow:;
    float h;
    return dry_ctx(w,ctx,p,true,&h);
}
static bool fast_dry_no_h(const MacroWorld *w,RoadSeedCtx *ctx,RoadPoint p) {
    return fast_dry_no_h_cells(w,ctx,ctx?ctx->cell_flags:NULL,p);
}
/* 针对舆图窄河道中心线求交 */
static bool crosses_channel_ctx(const MacroWorld *w,int cell,RoadPoint a,double dx,double dz,
                                int *tested,int *tested_count) {
    RiverDetailCandidates rivers;
    if(!qlcg_river_detail_candidates(w,cell,&rivers)) return false;
    RiverMapPoint shape[HYDROLOGY_PATH_POINTS];
    for(int i=0;i<rivers.count;i++) {
        int edge=rivers.edges[i];
        bool seen=false;
        for(int k=0;k<*tested_count;k++) if(tested[k]==edge) { seen=true; break; }
        if(seen) continue;
        if(*tested_count<64) tested[(*tested_count)++]=edge;
        if(!qlcg_river_edge_overlaps_segment(w,edge,a.x,a.z,dx,dz)) continue;
        int count=qlcg_river_map_path(w,edge,shape,HYDROLOGY_PATH_POINTS);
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
static bool land_line_ctx(const MacroWorld *w,RoadSeedCtx *ctx,RoadPoint a,RoadPoint b,bool local) {
    double dx=qlcg_road_dx(w,a.x,b.x),dz=b.z-a.z,length=hypot(dx,dz);
    if(length<.01) return true;
    double grid=w->columns?w->circumference/w->columns:CHUNK_SIZE;
    double step=local?8:fmax(12,grid/12);
    int steps=(int)ceil(length/step);
    if(steps>8192) return false;
    float last=0;int previous=-1,tested[64],tested_count=0;
    for(int i=0;i<=steps;i++) {
        double t=(double)i/steps;float h;
        RoadPoint sample=qlcg_road_canonical(w,(RoadPoint){a.x+dx*t,a.z+dz*t});
        if(!dry_ctx(w,ctx,sample,local,&h)) return false;
        if(!local && w->main_river_width && w->receiver && w->neighbors) {
            int cell=qlcg_world_cell_at_wxz(w,(float)sample.x,(float)sample.z);
            if(cell!=previous && (!ctx || !ctx->cell_flags || (ctx->cell_flags[cell]&CELL_RISK_RIVER)) &&
               crosses_channel_ctx(w,cell,a,dx,dz,tested,&tested_count)) return false;
            previous=cell;
        }
        if(i && fabsf(h-last)>2+length/steps*.60) return false;
        last=h;
    }
    return true;
}
bool qlcg_road_land_line(const MacroWorld *w,RoadPoint a,RoadPoint b,bool local) {
    return land_line_ctx(w,NULL,a,b,local);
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
static bool path_ex(MacroWorld *w,RoadSeedCtx *ctx,int a,int b,int owner,bool street_route,bool verified_local) {
    if(a<0 || b<0) return false;
    RoadNetwork *n=w->roads;
    if(a==b || joined(n,a,b)) return true;
    RoadPoint p=n->nodes[a].p,q=n->nodes[b].p,via[1];
    int style=surface_style(w,p,a),count=0;
    bool near=separation(w,p,q)<CHUNK_SIZE*4;
    if(street_route && fabs(qlcg_road_dx(w,p.x,q.x))>1 && fabs(p.z-q.z)>1) {
        RoadPoint k={q.x,p.z};
        if(land_line_ctx(w,ctx,p,k,near) && land_line_ctx(w,ctx,k,q,near)) via[count++]=k;
        else {
            k=(RoadPoint){p.x,q.z};
            if(land_line_ctx(w,ctx,p,k,near) && land_line_ctx(w,ctx,k,q,near)) via[count++]=k;
        }
    }
    if(!count && !verified_local && !land_line_ctx(w,ctx,p,q,near)) return true;
    return qlcg_road_link(w,a,b,via,count,owner,0,style,ROAD_NATURAL)>=0;
}
static bool path(MacroWorld *w,RoadSeedCtx *ctx,int a,int b,int owner,bool street_route) {
    return path_ex(w,ctx,a,b,owner,street_route,false);
}
static int seed_road_node(MacroWorld *w,RoadSeedCtx *ctx,RoadPoint p,int kind,int owner) {
    int before=w->roads?w->roads->nodes_used:0;
    int id=qlcg_road_node(w,p,kind,owner);
    if(ctx && id>=before && w->roads && w->roads->nodes[id].faction==owner) qlcg_road_owned_grid_add(&ctx->grid,w,id);
    return id;
}
static int nearest_owned(const MacroWorld *w,const OwnedGrid *g,int owner,RoadPoint p,int skip) {
    RoadNetwork *n=w->roads;
    if(g && !g->fallback && g->entries_used>0) {
        double lx=qlcg_road_dx(w,g->ox,p.x),lz=p.z-g->oz;
        if(qlcg_road_og_coord_ok(w,lx)) {
            int bx=(int)floor(lx/OG_BUCKET_M),bz=(int)floor(lz/OG_BUCKET_M);
            double best=INFINITY;int at=-1;
            for(int r=0;r<=4;r++) {
                for(int iz=-r;iz<=r;iz++) for(int ix=-r;ix<=r;ix++) {
                    if(r>0 && abs(ix)<r && abs(iz)<r) continue;
                    for(int e=qlcg_road_owned_grid_find_bucket(g,bx+ix,bz+iz);e>=0;e=g->entries[e].next) {
                        int id=g->entries[e].id; RoadNode node=n->nodes[id];
                        if(id==skip || node.kind==ROAD_LOT || (node.first<0 && node.kind!=ROAD_FLAG)) continue;
                        double d=separation(w,node.p,p);
                        if(d<best || (d==best && id>at)) {best=d;at=id;}
                    }
                }
                double lb=fmin(fmin(lx-(bx-r)*OG_BUCKET_M,(bx+r+1)*OG_BUCKET_M-lx),
                               fmin(lz-(bz-r)*OG_BUCKET_M,(bz+r+1)*OG_BUCKET_M-lz));
                if(at>=0 && best+1e-6<lb) return at;
            }
        }
    }
    double best=INFINITY;int at=-1;
    for(int i=n->owned[owner];i>=0;i=n->nodes[i].next_owned) {
        RoadNode node=n->nodes[i];
        if(i==skip || node.kind==ROAD_LOT || (node.first<0 && node.kind!=ROAD_FLAG)) continue;
        double d=separation(w,node.p,p);
        if(d<best) {best=d;at=i;}
    }
    return at;
}
static int flag_node(MacroWorld *w,RoadSeedCtx *ctx,const TerritoryFaction *f) {
    return seed_road_node(w,ctx,street(f->cx,f->cz),ROAD_FLAG,f->id);
}
static bool branch_to(MacroWorld *w,RoadSeedCtx *ctx,int owner,int id) {
    if(id<0) return false;
    if(w->roads->nodes[id].first>=0) return true;
    int near=nearest_owned(w,ctx?&ctx->grid:NULL,owner,w->roads->nodes[id].p,id);
    return near<0 || path(w,ctx,near,id,owner,true);
}
static bool lot_lane(MacroWorld *w,RoadSeedCtx *ctx,const TerritoryFaction *f,int cx,int cz,RoadPoint door) {
    int corner=seed_road_node(w,ctx,street(cx,cz),ROAD_JUNCTION,f->id);
    if(!branch_to(w,ctx,f->id,corner)) return false;
    if(!fast_dry_no_h(w,ctx,door)) {
        /* 入口临水时取近处干岸落点 */
        bool found=false;
        for(int r=1;r<=5 && !found;r++) for(int j=0;j<8;j++) {
            double angle=j*.7853981633974483;
            RoadPoint near=qlcg_road_canonical(w,(RoadPoint){door.x+r*cos(angle),door.z+r*sin(angle)});
            if(fast_dry_no_h(w,ctx,near)) {door=near;found=true;break;}
        }
    }
    int entrance=seed_road_node(w,ctx,door,ROAD_LOT,f->id);
    if(!path(w,ctx,corner,entrance,f->id,true)) return false;
    if(w->roads->nodes[entrance].first<0) {
        bool fallback=true;
        if(ctx && !ctx->grid.fallback) {
            double lx=qlcg_road_dx(w,ctx->grid.ox,door.x),lz=door.z-ctx->grid.oz;
            if(qlcg_road_og_coord_ok(w,lx)) {
                int bx=(int)floor(lx/OG_BUCKET_M),bz=(int)floor(lz/OG_BUCKET_M);
                int cand[128],ncand=0;
                for(int iz=-1;iz<=1;iz++) for(int ix=-1;ix<=1;ix++) {
                    for(int e=qlcg_road_owned_grid_find_bucket(&ctx->grid,bx+ix,bz+iz);e>=0;e=ctx->grid.entries[e].next) {
                        int i=ctx->grid.entries[e].id; RoadNode node=w->roads->nodes[i];
                        if(i==corner || node.first<0 || separation(w,node.p,door)>3*CHUNK_SIZE) continue;
                        if(ncand>=128) { ncand=-1; break; }
                        cand[ncand++]=i;
                    }
                    if(ncand<0) break;
                }
                if(ncand>=0) {
                    fallback=false;
                    for(int k=1;k<ncand;k++) {
                        int key=cand[k],p=k-1;
                        while(p>=0 && cand[p]<key) { cand[p+1]=cand[p]; p--; }
                        cand[p+1]=key;
                    }
                    for(int k=0;k<ncand;k++) {
                        if(!path(w,ctx,cand[k],entrance,f->id,true)) return false;
                        if(w->roads->nodes[entrance].first>=0) break;
                    }
                }
            }
        }
        if(fallback) {
            for(int i=w->roads->owned[f->id];i>=0;i=w->roads->nodes[i].next_owned) {
                RoadNode node=w->roads->nodes[i];
                if(i==corner || node.first<0 || separation(w,node.p,door)>3*CHUNK_SIZE) continue;
                if(!path(w,ctx,i,entrance,f->id,true)) return false;
                if(w->roads->nodes[entrance].first>=0) break;
            }
        }
    }
    return true;
}
static bool town_lanes(MacroWorld *w,RoadSeedCtx *ctx,const TerritoryFaction *f) {
    int flag=flag_node(w,ctx,f);if(flag<0) return false;
    for(int i=w->roads->owned[f->id];i>=0;i=w->roads->nodes[i].next_owned)
        if(w->roads->nodes[i].kind==ROAD_VILLAGE && !branch_to(w,ctx,f->id,i)) return false;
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
        if(!lot_lane(w,ctx,f,c->cx,c->cz,p)) return false;
    }
    int farms[QLCG_CIV_FARMS][2];
    int farm_count=qlcg_civ_farm_chunks(w,f,farms,QLCG_CIV_FARMS);
    for(int i=0;i<farm_count;i++) {
        int cx=farms[i][0],cz=farms[i][1];
        if(!lot_lane(w,ctx,f,cx,cz,(RoadPoint){(cx+.5)*CHUNK_SIZE,cz*CHUNK_SIZE+4})) return false;
    }
    return true;
}
/* 邻旗遇水时沿陆地邻格绕行 */
static bool intercity(MacroWorld *w,RoadSeedCtx *ctx,int a,int b,int owner) {
    RoadNetwork *n=w->roads;RoadPoint p=n->nodes[a].p,q=n->nodes[b].p;
    if(joined(n,a,b)) return true;
    if(land_line_ctx(w,ctx,p,q,false))
        return qlcg_road_link(w,a,b,NULL,0,owner,0,surface_style(w,p,b),ROAD_NATURAL)>=0;
    if(!w->neighbors || !w->water || !w->cell_count) return true;
    int start=qlcg_world_cell_at_wxz(w,(float)p.x,(float)p.z),goal=qlcg_world_cell_at_wxz(w,(float)q.x,(float)q.z);
    if(start==goal) return true;
    if(ctx && ctx->land_comp) {
        if(w->water[goal]) return true;
        if(!w->water[start]) {
            if(ctx->land_comp[start]!=ctx->land_comp[goal]) return true;
        } else {
            bool reach=false;
            for(int j=0;j<8;j++) {
                int nb=w->neighbors[start*8+j];
                if(nb>=0 && !w->water[nb] && ctx->land_comp[nb]==ctx->land_comp[goal]) { reach=true; break; }
            }
            if(!reach) return true;
        }
    }
    int *queue=NULL;bool reuse=false;
    int steps=qlcg_road_intercity_bfs(w,ctx,start,goal,&queue,&reuse);
    if(steps<0) return false;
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
        for(int j=1;j<used_points && land;j++) land=land_line_ctx(w,ctx,route[j-1],route[j],false);
        if(land) for(int j=1;j<used_points && ok;j++) {
            int to=j==used_points-1?b:seed_road_node(w,ctx,route[j],ROAD_PASS,owner);
            if(to<0) ok=false;
            else if(a!=to && !joined(n,a,to)) ok=qlcg_road_link(w,a,to,NULL,0,owner,0,surface_style(w,route[j],j),ROAD_NATURAL)>=0;
            a=to;
        }
    }
    if(!reuse) free(queue);
    free(route);return ok;
}
enum { MINE_LATTICE_BLOCK=16, PORT_PRESCAN_BLOCK=8 };
typedef struct {MacroWorld *w;int owner;RoadPoint center,best;double distance;} MineSearch;
typedef struct { bool ready,found; RoadPoint best; } MinePrescanResult;
typedef struct { int ix,iz; } MineLatticeJob;
typedef struct {
    bool ready,has_ore;
    int8_t lane;
    QlcgCaveOreSummary summary;
} MineLatticeOut;
typedef struct {
    const MacroWorld *world;
    const MineLatticeJob *jobs;
    int job_count;
    volatile int32_t next;
    bool lane_ok[QLCG_BATCH_LANES_MAX];
    MineLatticeOut *out;
} MinePrescanBatch;
typedef struct {
    bool ready;
    uint8_t hit_count;
    int8_t lane;
    RoadPoint banks[8];
} PortPrescanResult;
typedef struct {
    const MacroWorld *world;
    const uint8_t *cell_flags;
    const int *fids;
    int count;
    volatile int32_t next;
    bool lane_ok[QLCG_BATCH_LANES_MAX];
    PortPrescanResult *results;
} PortPrescanBatch;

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
static int mine_job_cmp(const void *a,const void *b) {
    const MineLatticeJob *x=a,*y=b;
    int xbz=x->iz>>2,ybz=y->iz>>2;
    if(xbz!=ybz) return xbz<ybz?-1:1;
    int xbx=x->ix>>2,ybx=y->ix>>2;
    if(xbx!=ybx) return xbx<ybx?-1:1;
    if(x->iz!=y->iz) return x->iz<y->iz?-1:1;
    return (x->ix>y->ix)-(x->ix<y->ix);
}
static int mine_ht_find(const int *ht,int mask,const MineLatticeJob *jobs,int ix,int iz) {
    unsigned h=qlcg_hash_u32((uint32_t)ix^qlcg_hash_u32((uint32_t)iz))&(unsigned)mask;
    for(int probe=0;probe<=mask;probe++) {
        int slot=ht[(h+(unsigned)probe)&(unsigned)mask];
        if(slot<0) return -1;
        if(jobs[slot].ix==ix && jobs[slot].iz==iz) return slot;
    }
    return -1;
}
static void mine_ht_insert(int *ht,int mask,const MineLatticeJob *jobs,int idx) {
    unsigned h=qlcg_hash_u32((uint32_t)jobs[idx].ix^qlcg_hash_u32((uint32_t)jobs[idx].iz))&(unsigned)mask;
    for(int probe=0;probe<=mask;probe++) {
        unsigned p=(h+(unsigned)probe)&(unsigned)mask;
        if(ht[p]<0) { ht[p]=idx; return; }
    }
}
static void mine_prescan_lane(void *context,int lane) {
    MinePrescanBatch *batch=context;
    QlcgSurfaceWorker *worker=NULL;
    const MacroWorld *surface=qlcg_surface_worker_begin(&worker,batch->world);
    if(!surface) return;
    for(;;) {
        int start=qlcg_atomic_fetch_add_i32(&batch->next,MINE_LATTICE_BLOCK);
        if(start>=batch->job_count) break;
        int end=start+MINE_LATTICE_BLOCK;
        if(end>batch->job_count) end=batch->job_count;
        for(int i=start;i<end;i++) {
            batch->out[i].has_ore=qlcg_cave_lattice_ore_summary(surface,batch->jobs[i].ix,batch->jobs[i].iz,&batch->out[i].summary);
            batch->out[i].lane=(int8_t)lane;
            batch->out[i].ready=true;
        }
    }
    batch->lane_ok[lane]=qlcg_surface_worker_end(&worker);
    qlcg_surface_worker_free(worker);
}
static MinePrescanResult *prescan_mines(const MacroWorld *w) {
    if(!w->opt.artificial_enabled || !w->opt.cave_generation || !w->cave_geology ||
       w->faction_count<=0) return NULL;
    int lanes=qlcg_batch_worker_lanes();
    if(lanes>QLCG_BATCH_LANES_MAX) lanes=QLCG_BATCH_LANES_MAX;
    int active=0,est_jobs=0;
    for(int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if(!f->active) continue;
        active++;
        int wrap,first,last,top,bottom;double cell;
        qlcg_cave_lattice_range(w,f->wx-256.,f->wz-256.,f->wx+256.,f->wz+256.,&wrap,&cell,&first,&last,&top,&bottom);
        if(last>=first && bottom>=top) est_jobs+=(last-first+1)*(bottom-top+1);
    }
    if(active<=0 || est_jobs<=0) return NULL;
    int hash_cap=1024;
    while(hash_cap<est_jobs*2) hash_cap<<=1;
    int mask=hash_cap-1;
    MineLatticeJob *jobs=malloc((size_t)est_jobs*sizeof(*jobs));
    int *ht=malloc((size_t)hash_cap*sizeof(*ht));
    if(!jobs || !ht) { free(jobs); free(ht); return NULL; }
    memset(ht,-1,(size_t)hash_cap*sizeof(*ht));
    int job_count=0;
    for(int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if(!f->active) continue;
        int wrap,first,last,top,bottom;double cell;
        qlcg_cave_lattice_range(w,f->wx-256.,f->wz-256.,f->wx+256.,f->wz+256.,&wrap,&cell,&first,&last,&top,&bottom);
        for(int iz=top;iz<=bottom;iz++) for(int ix=first;ix<=last;ix++) {
            int ixn=wrap?(ix%wrap+wrap)%wrap:ix;
            if(mine_ht_find(ht,mask,jobs,ixn,iz)>=0) continue;
            jobs[job_count]=(MineLatticeJob){ixn,iz};
            mine_ht_insert(ht,mask,jobs,job_count);
            job_count++;
        }
    }
    qsort(jobs,(size_t)job_count,sizeof(*jobs),mine_job_cmp);
    memset(ht,-1,(size_t)hash_cap*sizeof(*ht));
    for(int k=0;k<job_count;k++) {
        mine_ht_insert(ht,mask,jobs,k);
        qlcg_cave_lattice_prewarm(w,jobs[k].ix,jobs[k].iz);
    }
    if(lanes<=1 || active<2 || (qlcg_world_flat(w) && w->planes)) {
        free(ht); free(jobs); return NULL;
    }



    int blocks=(job_count+MINE_LATTICE_BLOCK-1)/MINE_LATTICE_BLOCK;
    int run_lanes=blocks<lanes?blocks:lanes;
    if(run_lanes<2) { free(ht); free(jobs); return NULL; }
    MinePrescanResult *results=calloc((size_t)w->faction_count,sizeof(*results));
    MineLatticeOut *lout=calloc((size_t)job_count,sizeof(*lout));
    if(!results || !lout) { free(results); free(lout); free(ht); free(jobs); return NULL; }
    QlcgFrameWorkers *workers=qlcg_frame_workers_create_n(run_lanes);
    if(workers) {
        MinePrescanBatch batch={.world=w,.jobs=jobs,.job_count=job_count,.next=0,.out=lout};
        qlcg_frame_workers_run(workers,mine_prescan_lane,&batch,run_lanes);
        qlcg_frame_workers_free(workers);
        for(int k=0;k<job_count;k++) if(!batch.lane_ok[lout[k].lane]) lout[k].ready=false;
        for(int i=0;i<w->faction_count;i++) {
            const TerritoryFaction *f=w->factions+i;
            if(!f->active) continue;
            RoadPoint center={f->wx,f->wz},best={0};
            double best_d=256.0,x0=center.x-256.,x1=center.x+256.,z0=center.z-256.,z1=center.z+256.;
            int wrap,first,last,top,bottom;double cell;
            qlcg_cave_lattice_range(w,x0,z0,x1,z1,&wrap,&cell,&first,&last,&top,&bottom);
            bool ok=true;
            for(int iz=top;iz<=bottom && ok;iz++) for(int ix=first;ix<=last;ix++) {
                int ixn=wrap?(ix%wrap+wrap)%wrap:ix;
                int idx=mine_ht_find(ht,mask,jobs,ixn,iz);
                if(idx<0 || !lout[idx].ready) { ok=false; break; }
                if(!lout[idx].has_ore) continue;
                const QlcgCaveOreSummary *sm=&lout[idx].summary;
                double origin=(sm->max_x+(double)sm->min_x)*.5;
                double shift=wrap?round((center.x-origin)/w->circumference)*w->circumference:0;
                if(sm->max_x+shift<x0 || sm->min_x+shift>x1 || sm->max_z<z0 || sm->min_z>z1) continue;
                for(int p=0;p<sm->portal_count;p++) {
                    RoadPoint pt={shift?(double)(float)(sm->portal_x[p]+shift):sm->portal_x[p],sm->portal_z[p]};
                    double d=separation(w,center,pt);
                    if(d<best_d) { best=pt; best_d=d; }
                }
            }
            results[i]=(MinePrescanResult){.ready=ok,.found=ok && best_d<256.0,.best=best};
        }
    } else {
        free(results);
        results=NULL;
    }
    free(lout); free(ht); free(jobs);
    return results;
}
typedef bool (*PortBankFn)(RoadPoint bank,void *context);
static void walk_port_banks(const MacroWorld *w,RoadSeedCtx *ctx,const uint8_t *cell_flags,
                            RoadPoint center,PortBankFn on_bank,void *context) {
    if(!fast_dry_no_h_cells(w,ctx,cell_flags,center)) return;
    RoadPoint last[8];bool done[8]={0};
    for(int j=0;j<8;j++) last[j]=center;
    for(int radius=32;radius<=8192;radius=radius<128?radius+32:radius*2) for(int j=0;j<8;j++) {
        if(done[j]) continue;
        double angle=j*.7853981633974483;
        RoadPoint p=qlcg_road_canonical(w,(RoadPoint){center.x+cos(angle)*radius,center.z+sin(angle)*radius});
        if(!qlcg_road_in_world(w,p)) {done[j]=true;continue;}
        if(fast_dry_no_h_cells(w,ctx,cell_flags,p)) {last[j]=p;continue;}
        done[j]=true;
        RoadPoint bank=last[j],wet=p;
        while(separation(w,bank,wet)>.45) {
            RoadPoint m=qlcg_road_canonical(w,(RoadPoint){bank.x+.5*qlcg_road_dx(w,bank.x,wet.x),(bank.z+wet.z)*.5});
            if(fast_dry_no_h_cells(w,ctx,cell_flags,m)) bank=m;else wet=m;
        }
        bank=qlcg_road_canonical(w,(RoadPoint){bank.x-cos(angle)*.65,bank.z-sin(angle)*.65});
        if(!on_bank(bank,context)) return;
    }
}
static bool collect_port_bank(RoadPoint bank,void *context) {
    PortPrescanResult *out=context;
    out->banks[out->hit_count++]=bank;
    return true;
}
static void scan_port_banks(const MacroWorld *w,RoadSeedCtx *ctx,const uint8_t *cell_flags,
                            RoadPoint center,PortPrescanResult *out) {
    out->hit_count=0;
    walk_port_banks(w,ctx,cell_flags,center,collect_port_bank,out);
}
static void port_prescan_lane(void *context,int lane) {
    PortPrescanBatch *batch=context;
    QlcgSurfaceWorker *worker=NULL;
    const MacroWorld *surface=qlcg_surface_worker_begin(&worker,batch->world);
    if(!surface) return;
    for(;;) {
        int start=qlcg_atomic_fetch_add_i32(&batch->next,PORT_PRESCAN_BLOCK);
        if(start>=batch->count) break;
        int end=start+PORT_PRESCAN_BLOCK;
        if(end>batch->count) end=batch->count;
        for(int i=start;i<end;i++) {
            int fid=batch->fids[i];
            const TerritoryFaction *f=surface->factions+fid;
            scan_port_banks(surface,NULL,batch->cell_flags,(RoadPoint){f->wx,f->wz},batch->results+fid);
            batch->results[fid].lane=(int8_t)lane;
            batch->results[fid].ready=true;
        }
    }
    batch->lane_ok[lane]=qlcg_surface_worker_end(&worker);
    qlcg_surface_worker_free(worker);
}
static PortPrescanResult *prescan_ports(const MacroWorld *w,const RoadSeedCtx *ctx) {
    if(!w->height || !w->water || !ctx || !ctx->cell_flags || w->decor_ready || w->chunk_deltas || w->faction_count<=1)
        return NULL;
    int lanes=qlcg_batch_worker_lanes();
    if(lanes>QLCG_BATCH_LANES_MAX) lanes=QLCG_BATCH_LANES_MAX;
    if(lanes<=1) return NULL;
    PortPrescanResult *results=calloc((size_t)w->faction_count,sizeof(*results));
    int *fids=malloc((size_t)w->faction_count*sizeof(*fids));
    if(!results || !fids) { free(results); free(fids); return NULL; }
    int active=0;
    for(int i=0;i<w->faction_count;i++) if(w->factions[i].active) fids[active++]=i;
    int blocks=(active+PORT_PRESCAN_BLOCK-1)/PORT_PRESCAN_BLOCK;
    int run_lanes=blocks<lanes?blocks:lanes;
    if(run_lanes<2) { free(results); free(fids); return NULL; }
    QlcgFrameWorkers *workers=qlcg_frame_workers_create_n(run_lanes);
    if(workers) {
        PortPrescanBatch batch={.world=w,.cell_flags=ctx->cell_flags,.fids=fids,.count=active,.next=0,.results=results};
        qlcg_frame_workers_run(workers,port_prescan_lane,&batch,run_lanes);
        qlcg_frame_workers_free(workers);
        for(int i=0;i<active;i++) {
            int fid=fids[i];
            if(results[fid].ready && !batch.lane_ok[results[fid].lane]) results[fid].ready=false;
        }
    } else {
        free(results);
        results=NULL;
    }
    free(fids);
    return results;
}
typedef struct { MacroWorld *w; RoadSeedCtx *ctx; int fid; bool ok; } PortConnectState;
static bool try_port_bank(MacroWorld *w,RoadSeedCtx *ctx,int fid,RoadPoint bank,bool *out_ok) {
    int from=nearest_owned(w,ctx?&ctx->grid:NULL,fid,bank,-1);
    if(from<0 || !land_line_ctx(w,ctx,w->roads->nodes[from].p,bank,true)) return false;
    int pnode=seed_road_node(w,ctx,bank,ROAD_PORT,fid);
    bool same_pt=pnode>=0 && w->roads->nodes[pnode].p.x==bank.x && w->roads->nodes[pnode].p.z==bank.z;
    bool verified=same_pt && separation(w,w->roads->nodes[from].p,bank)<CHUNK_SIZE*4;
    *out_ok=path_ex(w,ctx,from,pnode,fid,false,verified);
    return true;
}
static bool connect_port_bank(RoadPoint bank,void *context) {
    PortConnectState *s=context;
    return !try_port_bank(s->w,s->ctx,s->fid,bank,&s->ok);
}
static bool local_sites(MacroWorld *w,RoadSeedCtx *ctx,const TerritoryFaction *f,
                        const MinePrescanResult *mine,const PortPrescanResult *port) {
    RoadPoint center={f->wx,f->wz};
    if(w->opt.cave_generation && w->cave_geology) {
        if(mine && mine->ready) {
            if(mine->found && !branch_to(w,ctx,f->id,seed_road_node(w,ctx,mine->best,ROAD_MINE,f->id))) return false;
        } else {
            MineSearch search={w,f->id,center,{0},256};
            qlcg_cave_visit_ore(w,center.x-256,center.z-256,center.x+256,center.z+256,mine_mouth,&search);
            if(search.distance<256 && !branch_to(w,ctx,f->id,seed_road_node(w,ctx,search.best,ROAD_MINE,f->id))) return false;
        }
    }
    if(!w->height || !w->water) return true;
    bool ok=true;
    if(port && port->ready) {
        for(int i=0;i<port->hit_count;i++)
            if(try_port_bank(w,ctx,f->id,port->banks[i],&ok)) return ok;
        return true;
    }
    /* 路端停在采样岸线前干岸处 */
    PortConnectState state={w,ctx,f->id,true};
    walk_port_banks(w,ctx,ctx?ctx->cell_flags:NULL,center,connect_port_bank,&state);
    return state.ok;
}
static bool seed_town_ex(MacroWorld *w,RoadSeedCtx *ctx,const TerritoryFaction *f,
                         const MinePrescanResult *mine,const PortPrescanResult *port) {
    if(!f->active || !w->opt.artificial_enabled) return true;
    int old_edges=w->roads?w->roads->edges_used:0;
    if(ctx) qlcg_road_owned_grid_begin(&ctx->grid,w,f);
    if(!town_lanes(w,ctx,f) || !local_sites(w,ctx,f,mine,port)) return false;
    int a=flag_node(w,ctx,f),nearest[3]={-1,-1,-1};double distances[3]={INFINITY,INFINITY,INFINITY};
    if(ctx && ctx->flag_ids && f->id>=0 && f->id<ctx->flag_count && a>=0 && w->roads->nodes[a].kind==ROAD_FLAG)
        ctx->flag_ids[f->id]=a;
    for(int i=0;i<w->faction_count;i++) {
        if(i==f->id || !w->factions[i].active) continue;
        int b=(ctx && ctx->flag_ids && i<ctx->flag_count)?ctx->flag_ids[i]:qlcg_road_find_node(w,street(w->factions[i].cx,w->factions[i].cz));
        if(b<0 || w->roads->nodes[b].kind!=ROAD_FLAG) continue;
        double d=separation(w,w->roads->nodes[a].p,w->roads->nodes[b].p);
        for(int j=0;j<3;j++) if(d<distances[j]) {
            for(int k=2;k>j;k--) {nearest[k]=nearest[k-1];distances[k]=distances[k-1];}
            nearest[j]=b;distances[j]=d;break;
        }
    }
    for(int j=0;j<3 && nearest[j]>=0;j++) {
        int before=w->roads->edges_used;
        if(!intercity(w,ctx,a,nearest[j],f->id)) return false;
        if(w->roads->edges_used>before || joined(w->roads,a,nearest[j])) break;
    }
    if(w->decor_ready) for(int i=old_edges;i<w->roads->edges_used;i++) qlcg_road_changed(w,i);
    return true;
}
bool qlcg_road_seed_town(MacroWorld *w,const TerritoryFaction *f) {
    return seed_town_ex(w,NULL,f,NULL,NULL);
}
bool qlcg_road_seed(MacroWorld *w) {
    qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 20);
    MinePrescanResult *mines=prescan_mines(w);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 180);
    RoadSeedCtx *ctx=qlcg_road_seed_ctx_init(w);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 280);
    PortPrescanResult *ports=prescan_ports(w,ctx);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 350);
    bool ok=true;
    for(int i=0;i<w->faction_count && ok;i++) {
        if((i&15)==0 && w->faction_count>0)
            qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 350+(int)((long long)i*630/w->faction_count));
        ok=seed_town_ex(w,ctx,w->factions+i,mines?mines+i:NULL,ports?ports+i:NULL);
    }
    qlcg_road_seed_ctx_free(ctx);
    free(ports);
    free(mines);
    if(ok) qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 1000);
    return ok;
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
        if(ends[j]>=0 && owner>=0) branch_to(w,NULL,owner,ends[j]);
    }
    int e=qlcg_road_link(w,ends[0],ends[1],via+1,r->count-2,owner,0,2,ROAD_BUILT);
    if(e>=0) w->roads->edges[e].tunnel=id;
    if(w->roads) for(int j=before;j<w->roads->edges_used;j++) if(!w->roads->edges[j].tunnel) qlcg_road_changed(w,j);
}
void qlcg_road_detach_tunnel(MacroWorld *w,unsigned id) {
    if(w->roads) for(int i=0;i<w->roads->edges_used;i++)
        if(w->roads->edges[i].tunnel==id) qlcg_road_remove(w,i);
}
