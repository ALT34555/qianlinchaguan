#include <stddef.h>
#include <string.h>
#include "surface_worker.h"
#include "systems/world/hydrology/hydrology_archive.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "surface_detail.h"
#include "surface_islands.h"
#include "systems/world/caves/world_caves.h"
#include <stdlib.h>

struct QlcgSurfaceWorker {
    const MacroWorld *owner;
    MacroWorld world;
};

void qlcg_surface_worker_free(QlcgSurfaceWorker *worker) {
    if(!worker) return;
    MacroWorld *w=&worker->world;
    qlcg_terrain_detail_free(w);
    qlcg_caves_world_free(w);
    qlcg_river_surface_free(w);
    qlcg_source_rivers_free(w);
    qlcg_islands_free(w);
    free(worker);
}

void qlcg_world_copy_surface(MacroWorld *dst,const MacroWorld *src) {
    memcpy(dst,src,offsetof(MacroWorld,factions));
    size_t flags=(size_t)src->faction_count;
    memcpy(dst->factions,src->factions,flags*sizeof(*src->factions));
    memcpy(dst->civ_sites,src->civ_sites,flags*sizeof(*src->civ_sites));
    dst->cultures.count=src->cultures.count;
    memcpy(dst->cultures.entries,src->cultures.entries,src->cultures.count*sizeof(QlcgCulture));
    dst->jurisdiction=NULL;dst->districts=NULL;
    dst->water_claims=NULL;
}

const MacroWorld *qlcg_surface_worker_begin(QlcgSurfaceWorker **slot,const MacroWorld *source) {
    if(qlcg_world_flat(source)&&source->planes) return NULL;
    QlcgSurfaceWorker *worker=*slot;
    if(worker&&(worker->owner!=source||qlcg_world_terrain_revision(&worker->world)!=qlcg_world_terrain_revision(source)||
        worker->world.delta_version!=source->delta_version)) {
        qlcg_surface_worker_free(worker);worker=NULL;
    }
    if(!worker) worker=calloc(1,sizeof(*worker));
    *slot=worker;
    if(!worker) return NULL;
    MacroWorld *w=&worker->world;
    struct TerrainDetailCache *detail=w->terrain_detail;
    struct CaveLatticeCache *caves=w->cave_cache;
    struct RiverSurfaceCache *rivers=w->river_surface;
    struct SourceRiverCache *sources=w->source_rivers;
    struct IslandCatalog *islands=w->island_catalog;
    /* 五种惰性缓存归作业 */
    qlcg_world_copy_surface(w,source);
    w->terrain_detail=detail;w->cave_cache=caves;w->river_surface=rivers;w->source_rivers=sources;w->island_catalog=islands;
    worker->owner=source;
    qlcg_river_archive_readonly_begin(w);
    return w;
}

bool qlcg_surface_worker_end(QlcgSurfaceWorker **slot) {
    if(qlcg_river_archive_readonly_end()) return true;
    qlcg_surface_worker_free(*slot);
    *slot=NULL;
    return false;
}
