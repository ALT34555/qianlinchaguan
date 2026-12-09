#include "world_road_seed_internal.h"
#include "systems/world/surface/surface_macro.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/hydrology/hydrology_oxbow.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static RoadPoint street(int cx,int cz) {return (RoadPoint){cx*(double)CHUNK_SIZE+1.5,cz*(double)CHUNK_SIZE+1.5};}

static bool cell_has_river(const MacroWorld *w,int i) {
    if(!w->river_width) return false;
    double width=w->main_river_width?fmax(w->main_river_width[i],w->river_width[i]):w->river_width[i];
    return width>0.0;
}

static void mark_nb_flag(const MacroWorld *w,uint8_t *flags,int c,uint8_t bit) {
    flags[c]|=bit;
    for(int k=0;k<8;k++) {
        int nb=w->neighbors[c*8+k];
        if(nb>=0 && nb<w->cell_count) flags[nb]|=bit;
    }
}

unsigned qlcg_road_og_hash(int bx,int bz) {
    return qlcg_hash_u32((uint32_t)bx^qlcg_hash_u32((uint32_t)bz))&OG_HASH_MASK;
}

bool qlcg_road_og_coord_ok(const MacroWorld *w,double dx) {
    return qlcg_world_flat(w) || w->circumference<=0 || fabs(dx)<w->circumference*0.20;
}

void qlcg_road_owned_grid_add(OwnedGrid *g,const MacroWorld *w,int id) {
    if(!g || g->fallback || !g->slots) return;
    double dx=qlcg_road_dx(w,g->ox,w->roads->nodes[id].p.x);
    double dz=w->roads->nodes[id].p.z-g->oz;
    if(!qlcg_road_og_coord_ok(w,dx)) { g->fallback=true; return; }
    int bx=(int)floor(dx/OG_BUCKET_M),bz=(int)floor(dz/OG_BUCKET_M);
    unsigned h=qlcg_road_og_hash(bx,bz);
    OwnedBucket *slot=NULL;
    for(int probe=0;probe<OG_HASH_SLOTS;probe++) {
        OwnedBucket *s=&g->slots[(h+(unsigned)probe)&OG_HASH_MASK];
        if(s->gen!=g->gen || (s->bx==bx && s->bz==bz)) { slot=s; break; }
    }
    if(!slot) { g->fallback=true; return; }
    if(slot->gen!=g->gen) {
        if(g->buckets_used>=OG_HASH_SLOTS/2) { g->fallback=true; return; }
        slot->bx=bx; slot->bz=bz; slot->head=-1; slot->gen=g->gen;
        g->buckets_used++;
    }
    if(g->entries_used>=g->entries_cap) {
        int cap=g->entries_cap?g->entries_cap*2:2048;
        OwnedEntry *next=realloc(g->entries,(size_t)cap*sizeof(*next));
        if(!next) { g->fallback=true; return; }
        g->entries=next; g->entries_cap=cap;
    }
    int e=g->entries_used++;
    g->entries[e]=(OwnedEntry){id,slot->head};
    slot->head=e;
}

void qlcg_road_owned_grid_begin(OwnedGrid *g,const MacroWorld *w,const TerritoryFaction *f) {
    if(!g || !g->slots) return;
    g->ox=f->wx; g->oz=f->wz;
    g->gen++;
    if(!g->gen) { memset(g->slots,0,OG_HASH_SLOTS*sizeof(*g->slots)); g->gen=1; }
    g->buckets_used=0; g->entries_used=0; g->fallback=false;
    if(!w->roads) return;
    for(int i=w->roads->owned[f->id];i>=0;i=w->roads->nodes[i].next_owned)
        qlcg_road_owned_grid_add(g,w,i);
}

int qlcg_road_owned_grid_find_bucket(const OwnedGrid *g,int bx,int bz) {
    unsigned h=qlcg_road_og_hash(bx,bz);
    for(int probe=0;probe<OG_HASH_SLOTS;probe++) {
        const OwnedBucket *s=&g->slots[(h+(unsigned)probe)&OG_HASH_MASK];
        if(s->gen!=g->gen) return -1;
        if(s->bx==bx && s->bz==bz) return s->head;
    }
    return -1;
}

void qlcg_road_seed_ctx_free(RoadSeedCtx *ctx) {
    if(!ctx) return;
    free(ctx->grid.slots); free(ctx->grid.entries);
    free(ctx->dry_cache); free(ctx->cell_flags);
    free(ctx->land_comp); free(ctx->bfs_prev);
    free(ctx->bfs_queue); free(ctx->bfs_stamp);
    free(ctx->flag_ids);
    free(ctx);
}

RoadSeedCtx *qlcg_road_seed_ctx_init(const MacroWorld *w) {
    RoadSeedCtx *ctx=calloc(1,sizeof(*ctx));
    if(!ctx) return NULL;
    ctx->grid.slots=calloc(OG_HASH_SLOTS,sizeof(*ctx->grid.slots));
    ctx->grid.entries=malloc(2048*sizeof(*ctx->grid.entries));
    if(ctx->grid.slots && ctx->grid.entries) ctx->grid.entries_cap=2048;
    else { free(ctx->grid.slots); free(ctx->grid.entries); ctx->grid.slots=NULL; ctx->grid.entries=NULL; ctx->grid.fallback=true; }
    ctx->dry_cache=calloc(DRY_CACHE_SLOTS,sizeof(*ctx->dry_cache));
    ctx->dry_gen=1;
    if(w->height && w->water && w->neighbors && w->cell_count>0 && w->columns>0 && w->rows>0 &&
       !w->decor_ready && !w->delta_count && !w->chunk_deltas && !w->event_cells) {
        ctx->cell_flags=calloc((size_t)w->cell_count,1);
        if(ctx->cell_flags) {
            for(int c=0;c<w->cell_count;c++) {
                if(w->water[c]==2 || qlcg_lake_overlaps_cell(w,c)) mark_nb_flag(w,ctx->cell_flags,c,CELL_RISK_LAKE);
                int edge_tmp;
                if(qlcg_lake_river_candidates(w,c,&edge_tmp,1)>0) mark_nb_flag(w,ctx->cell_flags,c,CELL_RISK_RIVER);
                if(qlcg_oxbow_plan(w,c)!=NULL) mark_nb_flag(w,ctx->cell_flags,c,CELL_RISK_OXBOW);
                if(cell_has_river(w,c)) {
                    mark_nb_flag(w,ctx->cell_flags,c,CELL_RISK_RIVER);
                    int cx=c%w->columns,cz=c/w->columns;
                    for(int dz=-2;dz<=2;dz++) for(int dx=-2;dx<=2;dx++) {
                        int nb=qlcg_macro_index(w,cx+dx,cz+dz);
                        if(nb>=0 && nb<w->cell_count) ctx->cell_flags[nb]|=CELL_RISK_RIVER;
                    }
                }
            }
        }
    }
    if(w->neighbors && w->water && w->cell_count>0) {
        ctx->land_comp=calloc((size_t)w->cell_count,sizeof(*ctx->land_comp));
        ctx->bfs_prev=malloc((size_t)w->cell_count*sizeof(*ctx->bfs_prev));
        ctx->bfs_queue=malloc((size_t)w->cell_count*sizeof(*ctx->bfs_queue));
        ctx->bfs_stamp=calloc((size_t)w->cell_count,sizeof(*ctx->bfs_stamp));
        if(!ctx->land_comp || !ctx->bfs_prev || !ctx->bfs_queue || !ctx->bfs_stamp) {
            free(ctx->land_comp); free(ctx->bfs_prev); free(ctx->bfs_queue); free(ctx->bfs_stamp);
            ctx->land_comp=ctx->bfs_prev=ctx->bfs_queue=ctx->bfs_stamp=NULL;
        } else {
            int32_t comp=0;
            for(int i=0;i<w->cell_count;i++) {
                if(w->water[i] || ctx->land_comp[i]) continue;
                ctx->land_comp[i]=++comp; ctx->bfs_queue[0]=i;
                int used=1;
                for(int k=0;k<used;k++) {
                    int u=ctx->bfs_queue[k];
                    for(int j=0;j<8;j++) {
                        int nb=w->neighbors[u*8+j];
                        if(nb<0 || w->water[nb] || ctx->land_comp[nb]) continue;
                        ctx->land_comp[nb]=comp; ctx->bfs_queue[used++]=nb;
                    }
                }
            }
        }
    }
    if(w->faction_count>0) {
        ctx->flag_ids=malloc((size_t)w->faction_count*sizeof(*ctx->flag_ids));
        if(ctx->flag_ids) {
            ctx->flag_count=w->faction_count;
            for(int i=0;i<w->faction_count;i++) {
                int b=w->factions[i].active?qlcg_road_find_node(w,street(w->factions[i].cx,w->factions[i].cz)):-1;
                ctx->flag_ids[i]=(b>=0 && w->roads->nodes[b].kind==ROAD_FLAG)?b:-1;
            }
        }
    }
    return ctx;
}

bool qlcg_road_land_same_comp(const MacroWorld *w,const RoadSeedCtx *ctx,int start,int goal) {
    if(!ctx || !ctx->land_comp || !w->water) return true;
    if(w->water[goal]) return false;
    if(!w->water[start]) return ctx->land_comp[start]==ctx->land_comp[goal];
    if(!w->neighbors) return false;
    for(int j=0;j<8;j++) {
        int nb=w->neighbors[start*8+j];
        if(nb>=0 && !w->water[nb] && ctx->land_comp[nb]==ctx->land_comp[goal]) return true;
    }
    return false;
}

/* 邻旗遇水时沿陆地邻格绕行 */
int qlcg_road_intercity_bfs(const MacroWorld *w,RoadSeedCtx *ctx,int start,int goal,int **out_queue,bool *out_reuse) {
    bool reuse=ctx && ctx->bfs_prev && ctx->bfs_queue && ctx->bfs_stamp;
    int *prev=NULL,*queue=NULL;
    int32_t *stamp=NULL,gen=0;
    if(reuse) {
        if(++ctx->bfs_gen<=0) {memset(ctx->bfs_stamp,0,(size_t)w->cell_count*sizeof(*ctx->bfs_stamp));ctx->bfs_gen=1;}
        gen=ctx->bfs_gen;prev=ctx->bfs_prev;queue=ctx->bfs_queue;stamp=ctx->bfs_stamp;
        stamp[start]=gen;
    } else {
        prev=malloc((size_t)w->cell_count*sizeof(*prev));queue=malloc((size_t)w->cell_count*sizeof(*queue));
        if(!prev || !queue) {free(prev);free(queue);return -1;}
        memset(prev,-1,(size_t)w->cell_count*sizeof(*prev));
    }
    prev[start]=start;queue[0]=start;
    for(int k=0,used=1;k<used && !(stamp?stamp[goal]==gen:prev[goal]>=0);k++) for(int j=0;j<8;j++) {
        int id=w->neighbors[queue[k]*8+j];
        if(id<0 || (stamp?stamp[id]==gen:prev[id]>=0) || w->water[id]) continue;
        if(stamp) stamp[id]=gen;
        prev[id]=queue[k];queue[used++]=id;
    }
    int steps=0;
    if(stamp?stamp[goal]==gen:prev[goal]>=0) for(int id=goal;;id=prev[id]) {queue[steps++]=id;if(id==start) break;}
    if(!reuse) free(prev);
    *out_queue=queue;*out_reuse=reuse;
    return steps;
}
