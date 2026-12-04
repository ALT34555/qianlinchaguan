/* 主河缓存、版本与编辑预览 */
#include "hydrology_river_internal.h"
#include "core/math_util.h"
#include <stdlib.h>

#define CURVE_LIMIT 128
#define CURVE_HASH (CURVE_LIMIT*2)
#define RIVER_CELL_CACHE 128

struct RiverSurfaceCache {
    uint32_t revision;
    unsigned long long serial;
    RiverCurve *items[CURVE_LIMIT];
    uint16_t index[CURVE_HASH];
    RiverCurve *detail_preview;
    RiverCellCache cells[RIVER_CELL_CACHE];
    JunctionSlot junctions[RIVER_CELL_CACHE];
};

static struct RiverSurfaceCache *surface_cache_at(const MacroWorld *w) {
    MacroWorld *mutable=(MacroWorld *)w;
    uint32_t revision=qlcg_world_terrain_revision(w);
    if (w->river_surface && w->river_surface->revision!=revision) qlcg_river_surface_free(mutable);
    if (!w->river_surface) {
        mutable->river_surface=calloc(1,sizeof(*w->river_surface));
        if (!w->river_surface) return NULL;
        mutable->river_surface->revision=revision;
    }
    return w->river_surface;
}

static unsigned curve_entry(const struct RiverSurfaceCache *cache,int cell) {
    unsigned at=qlcg_hash_u32((uint32_t)cell)&(CURVE_HASH-1);
    while (cache->index[at] && cache->items[cache->index[at]-1]->cell!=cell)
        at=(at+1)&(CURVE_HASH-1);
    return at;
}

static void curve_unindex(struct RiverSurfaceCache *cache,int cell) {
    unsigned at=curve_entry(cache,cell);
    cache->index[at]=0;
    for (unsigned scan=(at+1)&(CURVE_HASH-1);cache->index[scan];scan=(scan+1)&(CURVE_HASH-1)) {
        uint16_t entry=cache->index[scan];
        cache->index[scan]=0;
        cache->index[curve_entry(cache,cache->items[entry-1]->cell)]=entry;
    }
}

RiverCurve *qlcg_river_curve_at(const MacroWorld *w,int cell) {
    if (cell<0 || cell>=w->cell_count) return NULL;
    struct RiverSurfaceCache *cache=surface_cache_at(w);
    if (!cache) return NULL;
    unsigned entry=curve_entry(cache,cell);
    if (cache->index[entry]) {
        RiverCurve *c=cache->items[cache->index[entry]-1];
        c->used=++cache->serial;
        return c;
    }
    int slot=-1;
    for (int i=0;i<CURVE_LIMIT;i++) {
        RiverCurve *c=cache->items[i];
        if (!c) {slot=i;break;}
        if (!c->pin_count && (slot<0 || c->used<cache->items[slot]->used)) slot=i;
    }
    if (slot<0) return NULL;
    RiverCurve *c=qlcg_river_curve_build(w,cell); if (!c) return NULL;
    RiverCurve *old=cache->items[slot];
    if (old) {
        curve_unindex(cache,old->cell);
        qlcg_river_curve_free(old);
    }
    entry=curve_entry(cache,cell);
    cache->items[slot]=c;
    cache->index[entry]=(uint16_t)(slot+1);
    c->used=++cache->serial;
    return c;
}

void qlcg_river_surface_free(MacroWorld *w) {
    if (!w->river_surface) return;
    for (int i=0;i<CURVE_LIMIT;i++) qlcg_river_curve_free(w->river_surface->items[i]);
    free(w->river_surface); w->river_surface=NULL;
}

RiverCellCache *qlcg_river_candidate_slot(const MacroWorld *w,int cell) {
    struct RiverSurfaceCache *cache=surface_cache_at(w);
    return cache?&cache->cells[(cell^(cell>>8))&(RIVER_CELL_CACHE-1)]:NULL;
}
JunctionSlot *qlcg_river_junction_slot(const MacroWorld *w,int cell) {
    struct RiverSurfaceCache *cache=surface_cache_at(w);
    return cache?&cache->junctions[(cell^(cell>>8))&(RIVER_CELL_CACHE-1)]:NULL;
}
RiverCurve *qlcg_river_preview(const MacroWorld *w) {
    return w->river_surface?w->river_surface->detail_preview:NULL;
}
RiverCurve *qlcg_river_preview_swap(const MacroWorld *w,RiverCurve *preview) {
    if(!w->river_surface) return NULL;
    RiverCurve *previous=w->river_surface->detail_preview;
    w->river_surface->detail_preview=preview;
    return previous;
}
