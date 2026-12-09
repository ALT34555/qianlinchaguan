/* 路网初始化内部契约 */
#ifndef QLCG_WORLD_ROAD_SEED_INTERNAL_H
#define QLCG_WORLD_ROAD_SEED_INTERNAL_H

#include "world_road_internal.h"
#include "systems/world/settlement/world_claims.h"

enum { OG_HASH_SLOTS=4096, OG_HASH_MASK=4095, DRY_CACHE_SLOTS=16384, DRY_CACHE_MASK=16383 };
enum { CELL_RISK_LAKE=1, CELL_RISK_RIVER=2, CELL_RISK_OXBOW=4 };
#define OG_BUCKET_M (3.0*(double)CHUNK_SIZE)

typedef struct { int bx,bz,head; uint32_t gen; } OwnedBucket;
typedef struct { int id,next; } OwnedEntry;
typedef struct {
    double ox,oz;
    uint32_t gen;
    int buckets_used,entries_used,entries_cap;
    bool fallback;
    OwnedBucket *slots;
    OwnedEntry *entries;
} OwnedGrid;
typedef struct { uint64_t bx,bz; uint32_t gen; float h; uint8_t detailed,ok; } DryCacheSlot;
typedef struct {
    OwnedGrid grid;
    DryCacheSlot *dry_cache;
    uint32_t dry_gen;
    uint8_t *cell_flags;
    int32_t *land_comp,*bfs_prev,*bfs_queue,*bfs_stamp;
    int32_t bfs_gen;
    int *flag_ids,flag_count;
} RoadSeedCtx;

RoadSeedCtx *qlcg_road_seed_ctx_init(const MacroWorld *w);
void qlcg_road_seed_ctx_free(RoadSeedCtx *ctx);
void qlcg_road_owned_grid_begin(OwnedGrid *g,const MacroWorld *w,const TerritoryFaction *f);
void qlcg_road_owned_grid_add(OwnedGrid *g,const MacroWorld *w,int id);
int qlcg_road_owned_grid_find_bucket(const OwnedGrid *g,int bx,int bz);
unsigned qlcg_road_og_hash(int bx,int bz);
bool qlcg_road_og_coord_ok(const MacroWorld *w,double dx);
bool qlcg_road_land_same_comp(const MacroWorld *w, const RoadSeedCtx *ctx, int start, int goal);
int qlcg_road_intercity_bfs(const MacroWorld *w, RoadSeedCtx *ctx, int start, int goal, int **out_queue, bool *out_reuse);

#endif
