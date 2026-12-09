#include "systems/world/water/world_water_claims_internal.h"
#include "systems/world/world_gen_progress.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/surface/surface_detail.h"
#include "systems/world/surface/surface_islands.h"
#include "systems/world/surface/surface_macro.h"
#include "systems/world/surface/surface_worker.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/settlement/world_town.h"
#include "core/frame_workers.h"
#include "core/math_util.h"
#include "core/sync_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    SEA_TILE_SIDE=8,
    SEA_OWNER_MASK=4095,
    SEA_REACH_SHIFT=12,
    SEA_DRY=1u<<20,
    SEA_PENDING=1u<<21,
    SEA_WET_KNOWN=1u<<22
};
_Static_assert(MAX_FACTIONS<=SEA_OWNER_MASK,"sea tile owner field");
typedef struct { int x,z; uint16_t faction,rank; } SeaCell;
typedef struct {
    SeaCell *cells;
    size_t count,capacity;
    uint16_t rank[MAX_FACTIONS];
} SeaFront;
typedef struct { int x,z; uint32_t cells[SEA_TILE_SIDE][SEA_TILE_SIDE]; } SeaTile;
typedef struct {
    SeaTile *tiles;
    size_t count,capacity;
    uint32_t *index;
    size_t index_capacity;
    uint32_t last_tile;
} SeaGrid;

int qlcg_water_sea_range(int era) {
    return era>=QLCG_CIV_ANCIENT && era<=QLCG_CIV_FUTURE?4*(era-QLCG_CIV_ANCIENT+1):0;
}

const QlcgSeaRun *qlcg_water_sea_runs(const MacroWorld *w,size_t *count) {
    *count=w->water_claims?w->water_claims->sea_count:0;
    return *count?w->water_claims->sea:NULL;
}

typedef struct { double x,z; uint32_t area,balance; uint16_t faction; } SeaArea;

const QlcgSeaOverview *qlcg_water_sea_overview(const MacroWorld *w,size_t *count) {
    struct QlcgWaterClaims *claims=w->water_claims;
    *count=0;
    int side=w->opt.chunks_per_cell;
    if (!claims || !claims->sea_count || side<=0 || w->cell_count<=0) return NULL;
    if (!claims->sea_overview) {
        SeaArea *bins=calloc((size_t)w->cell_count,sizeof(*bins));
        if (!bins) return NULL;
        int x_offset=w->columns*side/2,z_offset=w->rows*side/2;
        for (size_t i=0;i<claims->sea_count;i++) {
            const QlcgSeaRun *r=claims->sea+i;
            int row=(r->z+z_offset)/side;
            for (int x=r->x,end=r->x+r->length;x<end;) {
                int col=(x+x_offset)/side;
                int next=(col+1)*side-x_offset;
                if (next>end) next=end;
                uint32_t area=(uint32_t)(next-x);
                SeaArea *bin=bins+row*w->columns+col;
                bin->x+=(x+area*.5)*area;
                bin->z+=(r->z+.5)*area;
                bin->area+=area;
                if (bin->faction==r->faction) bin->balance+=area;
                else if (bin->balance>=area) bin->balance-=area;
                else { bin->faction=r->faction; bin->balance=area-bin->balance; }
                x=next;
            }
        }
        size_t occupied=0;
        for (int i=0;i<w->cell_count;i++) occupied+=bins[i].area!=0;
        QlcgSeaOverview *overview=occupied?malloc(occupied*sizeof(*overview)):NULL;
        if (overview) {
            size_t at=0;
            for (int i=0;i<w->cell_count;i++) {
                const SeaArea *bin=bins+i;
                if (bin->area) overview[at++]=(QlcgSeaOverview){bin->x*CHUNK_SIZE/bin->area,
                    bin->z*CHUNK_SIZE/bin->area,bin->area,bin->faction};
            }
            claims->sea_overview=overview;
            claims->sea_overview_count=occupied;
        }
        free(bins);
    }
    *count=claims->sea_overview_count;
    return claims->sea_overview;
}

void qlcg_water_sea_index(struct QlcgWaterClaims *claims) {
    free(claims->sea_overview);
    claims->sea_overview=NULL;
    claims->sea_overview_count=0;
    memset(claims->first_run,0,sizeof(claims->first_run));
    if (claims->sea_count>claims->sea_index_capacity) {
        uint32_t *next=realloc(claims->sea_next,claims->sea_count*sizeof(*next));
        if (!next) return;
        claims->sea_next=next;
        claims->sea_index_capacity=claims->sea_count;
    }
    for (size_t i=claims->sea_count;i>0;i--) {
        int id=claims->sea[i-1].faction;
        claims->sea_next[i-1]=claims->first_run[id];
        claims->first_run[id]=(uint32_t)i;
    }
}

int qlcg_water_sea_owner(const MacroWorld *w,int cx,int cz) {
    size_t count;
    const QlcgSeaRun *runs=qlcg_water_sea_runs(w,&count);
    size_t lo=0,hi=count;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        const QlcgSeaRun *r=runs+mid;
        if (r->z<cz || (r->z==cz && r->x<=cx)) lo=mid+1;
        else hi=mid;
    }
    if (!lo) return -1;
    const QlcgSeaRun *r=runs+lo-1;
    return r->z==cz && cx-r->x<r->length?r->faction:-1;
}

float qlcg_water_coast_height(const MacroWorld *w,int cx,int cz) {
    if (!qlcg_claims_canonical(w,&cx,cz) || !w->water) return INFINITY;
    double x=(cx+.5)*(double)CHUNK_SIZE,z=(cz+.5)*(double)CHUNK_SIZE;
    if (!w->height) return w->water[qlcg_world_cell_at_wxz(w,(float)x,(float)z)]==1?-1.f:1.f;
    SurfaceMacroContext c=qlcg_macro_context(w,x,z);
    if (w->water[c.a]!=1 && w->water[c.b]!=1 && w->water[c.c]!=1 && w->water[c.d]!=1) return INFINITY;
    if (w->water[c.a]==1 && w->water[c.b]==1 && w->water[c.c]==1 && w->water[c.d]==1 &&
        !qlcg_island_at(w,x,z)) return (float)fmin(-.025,qlcg_read_macro(w,&c,w->height));
    return (float)qlcg_natural_base_height(w,x,z);
}

static bool sea_chunk_wet(const MacroWorld *w,int cx,int cz) {
    if (!qlcg_claims_canonical(w,&cx,cz) || !w->water) return false;
    double x=(cx+.5)*(double)CHUNK_SIZE,z=(cz+.5)*(double)CHUNK_SIZE;
    if (!w->height) return w->water[qlcg_world_cell_at_wxz(w,(float)x,(float)z)]==1;
    SurfaceMacroContext c=qlcg_macro_context(w,x,z);
    int wa=w->water[c.a],wb=w->water[c.b],wc=w->water[c.c],wd=w->water[c.d];
    if (wa!=1 && wb!=1 && wc!=1 && wd!=1) return false;
    if (wa==1 && wb==1 && wc==1 && wd==1 && !qlcg_island_at(w,x,z))
        return fmin(-.025,qlcg_read_macro(w,&c,w->height))<-.02;
    double base=qlcg_read_macro(w,&c,w->height),g=w->height_scale;
    int cpc=w->opt.chunks_per_cell;
    if (cpc>=16 && c.pole<0 && g>=0.05) {
        double margin_t=3.0/(double)cpc;
        if (c.tx>=margin_t && c.tx<=1.0-margin_t && c.tz>=margin_t && c.tz<=1.0-margin_t) {
            int ids[4]={c.a,c.b,c.c,c.d};
            double lo=INFINITY,hi=-INFINITY,gradient=0;
            bool has_river=false;
            for (int k=0;k<4;k++) {
                int id=ids[k];
                double h=w->height[id];
                double weight=(k%2?c.tx:1-c.tx)*(k/2?c.tz:1-c.tz);
                gradient+=weight*fabs(h-base);
                lo=fmin(lo,h); hi=fmax(hi,h);
                if (h>0 && ((w->river_width && w->river_width[id]>0) ||
                    (w->main_river_width && w->main_river_width[id]>0))) has_river=true;
            }
            if (!has_river) {
                gradient*=2.0;
                double delta=(hi-lo)*(5.0/(double)cpc);
                double band=fmax(16.0,fmin(340.0*g,gradient*.30));
                if (base<=-.76*band && base+delta+28.0*g<-1.0 && !qlcg_island_at(w,x,z)) return true;
                if (base>=band && base-delta>500.0*g+220.0 && !qlcg_island_at(w,x,z)) return false;
            }
        }
    }
    return (float)qlcg_natural_base_height(w,x,z)<-.02f;
}

static bool push(SeaFront *front,SeaCell cell) {
    if (front->count==front->capacity) {
        size_t capacity=front->capacity?2*front->capacity:256;
        if (capacity>UINT32_MAX/2 || capacity>SIZE_MAX/sizeof(*front->cells)) return false;
        SeaCell *cells=realloc(front->cells,capacity*sizeof(*cells));
        if (!cells) return false;
        front->cells=cells;
        front->capacity=capacity;
    }
    front->cells[front->count++]=cell;
    return true;
}

static size_t sea_slot(const SeaGrid *grid,int x,int z) {
    size_t mask=grid->index_capacity-1;
    size_t at=qlcg_hash_u32((uint32_t)x^qlcg_hash_u32((uint32_t)z))&mask;
    while (grid->index[at]) {
        const SeaTile *v=grid->tiles+grid->index[at]-1;
        if (v->x==x && v->z==z) break;
        at=(at+1)&mask;
    }
    return at;
}

static bool index_reserve(SeaGrid *grid) {
    if (grid->index_capacity>2*grid->count) return true;
    size_t capacity=grid->index_capacity?grid->index_capacity*2:256;
    if (capacity>SIZE_MAX/sizeof(*grid->index)) return false;
    uint32_t *index=calloc(capacity,sizeof(*index));
    if (!index) return false;
    free(grid->index);
    grid->index=index;
    grid->index_capacity=capacity;
    for (size_t i=0;i<grid->count;i++) {
        const SeaTile *v=grid->tiles+i;
        grid->index[sea_slot(grid,v->x,v->z)]=(uint32_t)i+1;
    }
    return true;
}

static uint32_t *sea_grid_cell(SeaGrid *grid,int x,int z) {
    int column=(unsigned)x&(SEA_TILE_SIDE-1),row=(unsigned)z&(SEA_TILE_SIDE-1);
    int tx=x-column,tz=z-row;
    if (grid->last_tile) {
        SeaTile *last=grid->tiles+grid->last_tile-1;
        if (last->x==tx && last->z==tz) return &last->cells[row][column];
    }
    if (!index_reserve(grid)) return NULL;
    size_t at=sea_slot(grid,tx,tz);
    if (!grid->index[at]) {
        if (grid->count==grid->capacity) {
            size_t capacity=grid->capacity?grid->capacity+grid->capacity/2:256;
            if (capacity>UINT32_MAX/2 || capacity>SIZE_MAX/sizeof(*grid->tiles)) return NULL;
            SeaTile *tiles=realloc(grid->tiles,capacity*sizeof(*tiles));
            if (!tiles) return NULL;
            grid->tiles=tiles;
            grid->capacity=capacity;
        }
        SeaTile *tile=grid->tiles+grid->count++;
        *tile=(SeaTile){.x=tx,.z=tz};
        grid->index[at]=(uint32_t)grid->count;
    }
    grid->last_tile=grid->index[at];
    return &grid->tiles[grid->last_tile-1].cells[row][column];
}

static bool seed_neighbors(const MacroWorld *w,SeaFront *front,int x,int z,int faction) {
    if (faction<0 || !qlcg_water_sea_range(w->factions[faction].era) || qlcg_water_coast_height(w,x,z)<0)
        return true;
    for (int k=0;k<4;k++) {
        int nx=x+qlcg_claim_directions[k][0],nz=z+qlcg_claim_directions[k][1];
        if (qlcg_claims_canonical(w,&nx,nz) && sea_chunk_wet(w,nx,nz) &&
            !push(front,(SeaCell){nx,nz,(uint16_t)faction,front->rank[faction]})) return false;
    }
    return true;
}

static bool seed_edge(const MacroWorld *w,SeaFront *front,int x,int z,int nx,int nz,float a,float b) {
    if ((a<-.02f)==(b<-.02f)) return true;
    if (a<-.02f) {int t=x;x=nx;nx=t;t=z;z=nz;nz=t;}
    if (!qlcg_claims_canonical(w,&nx,nz)) return true;
    int faction=qlcg_water_land_owner(w,x,z);
    return faction<0 || !qlcg_water_sea_range(w->factions[faction].era) ||
        push(front,(SeaCell){nx,nz,(uint16_t)faction,front->rank[faction]});
}

typedef struct { int x,z,width,height; } SeaRect;
enum { COAST_CACHE_SLOTS=16384 };
typedef struct { int x,z; float h; bool valid; } CoastSampleSlot;
typedef struct { CoastSampleSlot slots[COAST_CACHE_SLOTS]; } CoastSampleCache;

static float cached_coast_height(const MacroWorld *surface,CoastSampleCache *cache,int cx,int cz) {
    if (!qlcg_claims_canonical(surface,&cx,cz)) return INFINITY;
    if (!cache) return qlcg_water_coast_height(surface,cx,cz);
    size_t idx=qlcg_hash_u32((uint32_t)cx^qlcg_hash_u32((uint32_t)cz))&(COAST_CACHE_SLOTS-1);
    CoastSampleSlot *slot=cache->slots+idx;
    if (slot->valid && slot->x==cx && slot->z==cz) return slot->h;
    float h=qlcg_water_coast_height(surface,cx,cz);
    *slot=(CoastSampleSlot){cx,cz,h,true};
    return h;
}

static bool coast_trace(const MacroWorld *w,const MacroWorld *surface,CoastSampleCache *cache,
                        SeaFront *front,SeaRect r,float samples[3][3]) {
    float low=INFINITY,high=-INFINITY;
    for (int j=0;j<3;j++) for (int i=0;i<3;i++) {
        float h=samples[j][i];
        low=fminf(low,h);
        high=fmaxf(high,h);
    }
    if (r.width==1 && r.height==1) {
        return seed_edge(w,front,r.x,r.z,r.x+1,r.z,samples[0][0],samples[0][2]) &&
            seed_edge(w,front,r.x,r.z,r.x,r.z+1,samples[0][0],samples[2][0]);
    }
    float span=isfinite(high)?high-low:low;
    float margin=fmaxf(.035f,span*.55f);
    int step=w->opt.chunks_per_cell/8;
    if (step<4) step=4;
    float coarse_margin=fmaxf(margin,24.f*fmaxf(.1f,w->height_scale));
    if (low>coarse_margin || high < -coarse_margin || !isfinite(low)) return true;
    if (r.width<=step && r.height<=step && (low+.02f>margin || high+.02f< -margin)) return true;
    float a[3][3],b[3][3];
    if (r.width>=r.height) {
        int half=r.width/2;
        int zs[]={r.z,r.z+r.height/2,r.z+r.height};
        for (int i=0;i<3;i++) {
            a[i][0]=samples[i][0]; a[i][2]=samples[i][1];
            a[i][1]=half>1?cached_coast_height(surface,cache,r.x+half/2,zs[i]):a[i][0];
        }
        if (!coast_trace(w,surface,cache,front,(SeaRect){r.x,r.z,half,r.height},a)) return false;
        for (int i=0;i<3;i++) {
            b[i][0]=samples[i][1]; b[i][2]=samples[i][2];
            b[i][1]=r.width-half>1?cached_coast_height(surface,cache,r.x+half+(r.width-half)/2,zs[i]):b[i][0];
        }
        return coast_trace(w,surface,cache,front,(SeaRect){r.x+half,r.z,r.width-half,r.height},b);
    }
    int half=r.height/2;
    int xs[]={r.x,r.x+r.width/2,r.x+r.width};
    for (int i=0;i<3;i++) {
        a[0][i]=samples[0][i]; a[2][i]=samples[1][i];
        a[1][i]=half>1?cached_coast_height(surface,cache,xs[i],r.z+half/2):a[0][i];
    }
    if (!coast_trace(w,surface,cache,front,(SeaRect){r.x,r.z,r.width,half},a)) return false;
    for (int i=0;i<3;i++) {
        b[0][i]=samples[1][i]; b[2][i]=samples[2][i];
        b[1][i]=r.height-half>1?cached_coast_height(surface,cache,xs[i],r.z+half+(r.height-half)/2):b[0][i];
    }
    return coast_trace(w,surface,cache,front,(SeaRect){r.x,r.z+half,r.width,r.height-half},b);
}

static bool gather_coast(const MacroWorld *w,const MacroWorld *surface,CoastSampleCache *cache,
                         SeaFront *front,SeaRect r) {
    float samples[3][3];
    int xs[]={r.x,r.x+r.width/2,r.x+r.width},zs[]={r.z,r.z+r.height/2,r.z+r.height};
    for (int j=0;j<3;j++) for (int i=0;i<3;i++) samples[j][i]=cached_coast_height(surface,cache,xs[i],zs[j]);
    return coast_trace(w,surface,cache,front,r,samples);
}

static bool coastal_cell(const MacroWorld *w,int cell) {
    bool sea=w->water[cell]==1,land=w->water[cell]!=1;
    for (int k=0;k<8;k++) {
        int neighbor=w->neighbors[cell*8+k];
        if (neighbor<0) continue;
        sea|=w->water[neighbor]==1;
        land|=w->water[neighbor]!=1;
    }
    return sea && land;
}

static bool near_eligible_land(const MacroWorld *w,int cell) {
    for (int k=-1;k<8;k++) {
        int neighbor=k<0?cell:w->neighbors[cell*8+k];
        if (neighbor<0 || w->water[neighbor]==1 || w->water[neighbor]==2) continue;
        int id=w->jurisdiction[neighbor];
        if ((unsigned)id<(unsigned)w->faction_count && w->factions[id].active &&
            qlcg_water_sea_range(w->factions[id].era)) return true;
        for (id=qlcg_district_shared_first(w,neighbor);id>=0;id=qlcg_district_shared_next(w,id))
            if (w->factions[id].active && qlcg_water_sea_range(w->factions[id].era)) return true;
    }
    return false;
}

static bool cell_has_river(const MacroWorld *w,int cell) {
    if ((w->river_width && w->river_width[cell]>0) ||
        (w->main_river_width && w->main_river_width[cell]>0)) return true;
    for (int k=0;k<8;k++) {
        int nb=w->neighbors[cell*8+k];
        if (nb>=0 && ((w->river_width && w->river_width[nb]>0) ||
            (w->main_river_width && w->main_river_width[nb]>0))) return true;
    }
    return false;
}

static void prewarm_coastal_rivers(const MacroWorld *w) {
    if (!w->river_width || !w->receiver || !w->neighbors || w->cell_count<=0) return;
    uint8_t *seen=calloc((size_t)w->cell_count,1);
    if (!seen) return;
    for (int row=0;row<w->rows;row++) for (int col=0;col<w->columns;col++) {
        int cell=row*w->columns+col;
        if (!coastal_cell(w,cell) || !near_eligible_land(w,cell)) continue;
        for (int k=-1;k<8;k++) {
            int target=k<0?cell:w->neighbors[cell*8+k];
            if (target<0 || seen[target]) continue;
            seen[target]=1;
            if (cell_has_river(w,target)) {
                RiverDetailCandidates dummy;
                qlcg_river_detail_candidates(w,target,&dummy);
            }
        }
    }
    free(seen);
}

static bool gather_coast_cells(const MacroWorld *w,const MacroWorld *surface,SeaFront *front,
                               const int *cells,int start,int end) {
    int side=w->opt.chunks_per_cell;
    CoastSampleCache *cache=calloc(1,sizeof(*cache));
    bool ok=true;
    for (int i=start;i<end && ok;i++) {
        int cell=cells[i],col=cell%w->columns,row=cell/w->columns;
        int x=col*side-w->columns*side/2,z=row*side-w->rows*side/2;
        if (!gather_coast(w,surface,cache,front,(SeaRect){x,z,side,side})) ok=false;
    }
    free(cache);
    return ok;
}

enum { SEA_COAST_BLOCK=8, SEA_EVAL_BLOCK=256 };

typedef struct {
    const MacroWorld *world;
    const int *cells;
    int cell_count,block_count,lanes;
    volatile int32_t next_block;
    int8_t *block_lane;
    SeaFront fronts[QLCG_BATCH_LANES_MAX];
    bool ready[QLCG_BATCH_LANES_MAX];
} SeaCoastBatch;

static void gather_coast_lane(void *context,int lane) {
    SeaCoastBatch *batch=context;
    int side=batch->world->opt.chunks_per_cell;
    QlcgSurfaceWorker *worker=NULL;
    const MacroWorld *surface=qlcg_surface_worker_begin(&worker,batch->world);
    if (!surface) return;
    CoastSampleCache *cache=calloc(1,sizeof(*cache));
    bool ok=cache!=NULL;
    while (ok) {
        int b=qlcg_atomic_fetch_add_i32(&batch->next_block,1);
        if (b>=batch->block_count) break;
        batch->block_lane[b]=(int8_t)lane;
        int start=b*SEA_COAST_BLOCK,end=start+SEA_COAST_BLOCK;
        if (end>batch->cell_count) end=batch->cell_count;
        if (lane==0 && batch->cell_count>0)
            qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,120+(int)((long long)start*330/batch->cell_count));
        for (int i=start;i<end && ok;i++) {
            int cell=batch->cells[i],col=cell%batch->world->columns,row=cell/batch->world->columns;
            int x=col*side-batch->world->columns*side/2,z=row*side-batch->world->rows*side/2;
            ok=gather_coast(batch->world,surface,cache,batch->fronts+lane,(SeaRect){x,z,side,side});
        }
    }
    free(cache);
    batch->ready[lane]=qlcg_surface_worker_end(&worker) && ok;
    qlcg_surface_worker_free(worker);
}

static bool gather_district_seeds(const MacroWorld *w,SeaFront *front,QlcgFrameWorkers *workers,int lanes) {
    int *cells=w->cell_count>0?malloc((size_t)w->cell_count*sizeof(*cells)):NULL;
    if (w->cell_count>0 && !cells) return false;
    int cell_count=0;
    for (int cell=0;cell<w->cell_count;cell++)
        if (coastal_cell(w,cell) && near_eligible_land(w,cell)) cells[cell_count++]=cell;
    if (!cell_count) { free(cells); return true; }
    int block_count=(cell_count+SEA_COAST_BLOCK-1)/SEA_COAST_BLOCK;
    if (w->opt.chunks_per_cell<128 || !w->height || !workers || lanes<=1 ||
        cell_count<lanes || (qlcg_world_flat(w) && w->planes)) {
        bool ok=gather_coast_cells(w,w,front,cells,0,cell_count);
        free(cells);
        return ok;
    }
    prewarm_coastal_rivers(w);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,120);
    SeaCoastBatch *batch=calloc(1,sizeof(*batch));
    int8_t *block_lane=malloc((size_t)block_count);
    if (!batch || !block_lane) {
        free(batch); free(block_lane);
        bool ok=gather_coast_cells(w,w,front,cells,0,cell_count);
        free(cells);
        return ok;
    }
    memset(block_lane,-1,(size_t)block_count);
    batch->world=w; batch->cells=cells; batch->cell_count=cell_count;
    batch->block_count=block_count; batch->lanes=lanes; batch->block_lane=block_lane;
    for (int i=0;i<lanes;i++) memcpy(batch->fronts[i].rank,front->rank,sizeof(front->rank));
    qlcg_frame_workers_run(workers,gather_coast_lane,batch,lanes);
    bool ok=true;
    for (int i=0;i<lanes;i++) {
        SeaFront *local=batch->fronts+i;
        if (batch->ready[i]) for (size_t j=0;j<local->count && ok;j++) ok=push(front,local->cells[j]);
        free(local->cells);
    }
    for (int b=0;b<block_count && ok;b++) {
        int owner=block_lane[b];
        if (owner>=0 && batch->ready[owner]) continue;
        int start=b*SEA_COAST_BLOCK,end=start+SEA_COAST_BLOCK;
        if (end>cell_count) end=cell_count;
        ok=gather_coast_cells(w,w,front,cells,start,end);
    }
    free(block_lane);
    free(batch);
    free(cells);
    return ok;
}

static bool coastal_index(const MacroWorld *w,struct QlcgWaterClaims *claims) {
    if (claims->coastal_next && claims->coastal_revision==w->jurisdiction_revision) return true;
    if (!claims->coastal_next) claims->coastal_next=malloc((size_t)w->cell_count*sizeof(*claims->coastal_next));
    if (!claims->coastal_next) return false;
    memset(claims->first_coast,0xff,sizeof(claims->first_coast));
    for (int cell=w->cell_count-1;cell>=0;cell--) {
        int owner=w->jurisdiction[cell];
        if ((unsigned)owner>=(unsigned)w->faction_count || w->water[cell] || !coastal_cell(w,cell)) continue;
        claims->coastal_next[cell]=claims->first_coast[owner];
        claims->first_coast[owner]=cell;
    }
    claims->coastal_revision=w->jurisdiction_revision;
    return true;
}

static bool coastal_candidate(const MacroWorld *w,int faction,int x,int z,int dx,int dz,int span,QlcgWaterTarget *out) {
    if (qlcg_water_coast_height(w,x,z)<-.02f ||
        qlcg_water_coast_height(w,x+dx*span,z+dz*span)>=-.02f) return false;
    int land=0,sea=span;
    while (sea-land>1) {
        int mid=land+(sea-land)/2;
        if (qlcg_water_coast_height(w,x+dx*mid,z+dz*mid)<-.02f) sea=mid;
        else land=mid;
    }
    if (qlcg_water_land_owner(w,x+dx*land,z+dz*land)!=faction) return false;
    return qlcg_water_target(w,(x+dx*sea+.5)*CHUNK_SIZE,(z+dz*sea+.5)*CHUNK_SIZE,out) &&
        qlcg_water_can_claim(w,out,faction);
}

bool qlcg_water_ai_coast(const MacroWorld *w,int faction,QlcgWaterTarget *target) {
    if (!w->districts || !w->jurisdiction || !w->neighbors) return false;
    struct QlcgWaterClaims *claims=qlcg_water_claims_ensure((MacroWorld *)w);
    if (!claims || !coastal_index(w,claims)) return false;
    int span=w->opt.chunks_per_cell;
    for (int cell=claims->first_coast[faction];cell>=0;cell=claims->coastal_next[cell]) {
        int x=cell%w->columns,z=cell/w->columns;
        int cx=x*span-w->columns*span/2+span/2,cz=z*span-w->rows*span/2+span/2;
        for (int k=0;k<4;k++) {
            int dx=qlcg_claim_directions[k][0],dz=qlcg_claim_directions[k][1];
            if (qlcg_world_flat(w) && (x+dx<0 || x+dx>=w->columns || z+dz<0 || z+dz>=w->rows)) continue;
            if (w->water[qlcg_macro_index(w,x+dx,z+dz)]!=1) continue;
            for (int offset=-1;offset<=1;offset++)
                if (coastal_candidate(w,faction,cx+dz*offset*(span/4),cz+dx*offset*(span/4),dx,dz,span,target)) return true;
        }
    }
    return false;
}

static int seed_order(const void *a,const void *b) {
    const SeaCell *x=a,*y=b;
    return (x->rank>y->rank)-(x->rank<y->rank);
}

static int tile_order(const void *a,const void *b) {
    const SeaTile *x=a,*y=b;
    if (x->z!=y->z) return x->z<y->z?-1:1;
    return (x->x>y->x)-(x->x<y->x);
}

static bool sea_reached_cached(SeaGrid *grid,SeaCell p,int remaining,bool *extend) {
    uint32_t *cell=sea_grid_cell(grid,p.x,p.z);
    if (!cell) return false;
    *extend=false;
    uint32_t val=*cell;
    if (val&SEA_DRY) return true;
    int owner=(int)(val&SEA_OWNER_MASK);
    int reach=(int)((val>>SEA_REACH_SHIFT)&255u);
    if (owner && reach>=remaining) return true;
    /* 先到先占，后到仍可再延伸 */
    *cell=(uint32_t)(owner?owner:p.faction+1)|((uint32_t)remaining<<SEA_REACH_SHIFT);
    *extend=remaining>0;
    return true;
}

typedef struct { int x,z; uint32_t ref,key; } SeaPendItem;
typedef struct {
    SeaPendItem *items,*scratch;
    uint8_t *wet;
    uint32_t *radix_counts;
    int8_t *block_lane;
    size_t count,capacity,block_cap;
} SeaPending;
typedef struct {
    const MacroWorld *world;
    const SeaPendItem *items;
    uint8_t *wet;
    size_t count;
    int block_count,lanes;
    volatile int32_t next_block;
    int8_t *block_lane;
    QlcgSurfaceWorker **surface_workers;
    bool ready[QLCG_BATCH_LANES_MAX];
} SeaEvalBatch;

static void radix_sort_pending(SeaPending *p) {
    if (p->count<256 || !p->radix_counts || !p->scratch) return;
    uint32_t *counts=p->radix_counts;
    for (int pass=0;pass<2;pass++) {
        memset(counts,0,65536*sizeof(*counts));
        int shift=pass*16;
        const SeaPendItem *src=pass?p->scratch:p->items;
        SeaPendItem *dst=pass?p->items:p->scratch;
        for (size_t i=0;i<p->count;i++) counts[(src[i].key>>shift)&0xFFFFu]++;
        uint32_t sum=0;
        for (int b=0;b<65536;b++) { uint32_t c=counts[b]; counts[b]=sum; sum+=c; }
        for (size_t i=0;i<p->count;i++) {
            uint32_t k=(src[i].key>>shift)&0xFFFFu;
            dst[counts[k]++]=src[i];
        }
    }
}

static bool push_pend(SeaPending *pending,SeaPendItem item) {
    if (pending->count==pending->capacity) {
        size_t capacity=pending->capacity?2*pending->capacity:512;
        if (capacity>UINT32_MAX/2 || capacity>SIZE_MAX/sizeof(*pending->items)) return false;
        SeaPendItem *items=realloc(pending->items,capacity*sizeof(*items));
        if (!items) return false;
        pending->items=items;
        SeaPendItem *scratch=realloc(pending->scratch,capacity*sizeof(*scratch));
        if (!scratch) return false;
        pending->scratch=scratch;
        uint8_t *wet=realloc(pending->wet,capacity*sizeof(*wet));
        if (!wet) return false;
        pending->wet=wet;
        pending->capacity=capacity;
    }
    pending->items[pending->count++]=item;
    return true;
}

static void eval_sea_lane(void *context,int lane) {
    SeaEvalBatch *batch=context;
    const MacroWorld *surface=qlcg_surface_worker_begin(batch->surface_workers+lane,batch->world);
    if (!surface) { batch->ready[lane]=false; return; }
    for (;;) {
        int b=qlcg_atomic_fetch_add_i32(&batch->next_block,1);
        if (b>=batch->block_count) break;
        batch->block_lane[b]=(int8_t)lane;
        size_t start=(size_t)b*SEA_EVAL_BLOCK,end=start+SEA_EVAL_BLOCK;
        if (end>batch->count) end=batch->count;
        for (size_t i=start;i<end;i++)
            batch->wet[i]=sea_chunk_wet(surface,batch->items[i].x,batch->items[i].z)?1:0;
    }
    batch->ready[lane]=qlcg_surface_worker_end(batch->surface_workers+lane);
}

static void eval_sea_coords(const MacroWorld *w,QlcgFrameWorkers *workers,int lanes,
                            QlcgSurfaceWorker *surface_workers[QLCG_BATCH_LANES_MAX],SeaPending *pending) {
    if (pending->count<256 || !workers || lanes<=1 || !w->height || (qlcg_world_flat(w) && w->planes)) {
        for (size_t i=0;i<pending->count;i++)
            pending->wet[i]=sea_chunk_wet(w,pending->items[i].x,pending->items[i].z)?1:0;
        return;
    }
    size_t blocks=(pending->count+SEA_EVAL_BLOCK-1)/SEA_EVAL_BLOCK;
    if (blocks>pending->block_cap) {
        int8_t *bl=realloc(pending->block_lane,blocks);
        if (!bl) {
            for (size_t i=0;i<pending->count;i++)
                pending->wet[i]=sea_chunk_wet(w,pending->items[i].x,pending->items[i].z)?1:0;
            return;
        }
        pending->block_lane=bl;
        pending->block_cap=blocks;
    }
    memset(pending->block_lane,-1,blocks);
    SeaEvalBatch batch={.world=w,.items=pending->items,.wet=pending->wet,.count=pending->count,
        .block_count=(int)blocks,.lanes=lanes,.block_lane=pending->block_lane,.surface_workers=surface_workers};
    qlcg_frame_workers_run(workers,eval_sea_lane,&batch,lanes);
    for (int b=0;b<batch.block_count;b++) {
        int owner=batch.block_lane[b];
        if (owner>=0 && batch.ready[owner]) continue;
        size_t start=(size_t)b*SEA_EVAL_BLOCK,end=start+SEA_EVAL_BLOCK;
        if (end>pending->count) end=pending->count;
        for (size_t i=start;i<end;i++)
            pending->wet[i]=sea_chunk_wet(w,pending->items[i].x,pending->items[i].z)?1:0;
    }
}

static bool prepare_seeds(const MacroWorld *w,SeaGrid *grid,SeaFront *front) {
    if (front->count) qsort(front->cells,front->count,sizeof(*front->cells),seed_order);
    size_t seeds=front->count;
    front->count=0;
    for (size_t i=0;i<seeds;i++) {
        SeaCell seed=front->cells[i];
        int remaining=qlcg_water_sea_range(w->factions[seed.faction].era)-1;
        bool extend;
        if (!sea_reached_cached(grid,seed,remaining,&extend)) return false;
        if (extend) front->cells[front->count++]=seed;
    }
    return true;
}

static bool grow_sea(const MacroWorld *w,SeaGrid *grid,SeaFront *front,QlcgFrameWorkers *workers,int lanes) {
    if (!prepare_seeds(w,grid,front)) return false;
    SeaFront next={0};
    SeaPending pending={.radix_counts=malloc(65536*sizeof(uint32_t))};
    QlcgSurfaceWorker *surface_workers[QLCG_BATCH_LANES_MAX]={0};
    uint32_t *step_refs=NULL;
    size_t step_ref_cap=0;
    bool ok=pending.radix_counts!=NULL;
    int max_range=1;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active) {
        int r=qlcg_water_sea_range(w->factions[i].era);
        if (r>max_range) max_range=r;
    }
    for (int step=2;front->count && ok;step++) {
        qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,450+(int)((long long)(step-1)*500/max_range));
        pending.count=0;
        if (front->count*4>step_ref_cap) {
            size_t cap=front->count*4;
            if (cap<step_ref_cap*2) cap=step_ref_cap*2;
            uint32_t *refs=realloc(step_refs,cap*sizeof(*refs));
            if (!refs) { ok=false; break; }
            step_refs=refs;
            step_ref_cap=cap;
        }
        for (size_t i=0;i<front->count && ok;i++) {
            SeaCell p=front->cells[i];
            int remaining=qlcg_water_sea_range(w->factions[p.faction].era)-step;
            for (int k=0;k<4;k++) {
                int qx=p.x+qlcg_claim_directions[k][0],qz=p.z+qlcg_claim_directions[k][1];
                if (!qlcg_claims_canonical(w,&qx,qz)) { step_refs[i*4+k]=UINT32_MAX; continue; }
                uint32_t *cell=sea_grid_cell(grid,qx,qz);
                if (!cell) { ok=false; break; }
                uint32_t val=*cell;
                int owner=(int)(val&SEA_OWNER_MASK),reach=(int)((val>>SEA_REACH_SHIFT)&255u);
                if ((val&SEA_DRY) || (owner && reach>=remaining)) { step_refs[i*4+k]=UINT32_MAX; continue; }
                uint32_t ref=((grid->last_tile-1u)<<6)|(((uint32_t)qz&7u)<<3)|((uint32_t)qx&7u);
                step_refs[i*4+k]=ref;
                if (val==0) {
                    *cell=SEA_PENDING;
                    uint32_t key=(((uint32_t)((qz>>5)+32768)&0xFFFFu)<<16)|((uint32_t)((qx>>5)+32768)&0xFFFFu);
                    if (!push_pend(&pending,(SeaPendItem){qx,qz,ref,key})) { ok=false; break; }
                }
            }
        }
        if (ok && pending.count) {
            radix_sort_pending(&pending);
            eval_sea_coords(w,workers,lanes,surface_workers,&pending);
            for (size_t i=0;i<pending.count;i++) {
                uint32_t r=pending.items[i].ref;
                grid->tiles[r>>6].cells[(r>>3)&7u][r&7u]=pending.wet[i]?SEA_WET_KNOWN:SEA_DRY;
            }
        }
        for (size_t i=0;i<front->count && ok;i++) {
            SeaCell p=front->cells[i];
            int remaining=qlcg_water_sea_range(w->factions[p.faction].era)-step;
            for (int k=0;k<4 && ok;k++) {
                uint32_t r=step_refs[i*4+k];
                if (r==UINT32_MAX) continue;
                uint32_t *cell=&grid->tiles[r>>6].cells[(r>>3)&7u][r&7u];
                uint32_t val=*cell;
                int owner=(int)(val&SEA_OWNER_MASK),reach=(int)((val>>SEA_REACH_SHIFT)&255u);
                if ((val&SEA_DRY) || (owner && reach>=remaining)) continue;
                *cell=(uint32_t)(owner?owner:p.faction+1)|((uint32_t)remaining<<SEA_REACH_SHIFT);
                if (remaining>0) {
                    SeaCell q={p.x+qlcg_claim_directions[k][0],p.z+qlcg_claim_directions[k][1],p.faction,p.rank};
                    qlcg_claims_canonical(w,&q.x,q.z);
                    ok=push(&next,q);
                }
            }
        }
        SeaCell *cells=front->cells;
        size_t capacity=front->capacity;
        front->cells=next.cells; front->capacity=next.capacity; front->count=next.count;
        next.cells=cells; next.capacity=capacity; next.count=0;
    }
    for (int i=0;i<lanes;i++) qlcg_surface_worker_free(surface_workers[i]);
    free(step_refs);
    free(pending.block_lane);
    free(pending.radix_counts);
    free(pending.items);
    free(pending.scratch);
    free(pending.wet);
    free(next.cells);
    return ok;
}

static size_t collect_runs(const SeaGrid *grid,QlcgSeaRun *runs) {
    size_t count=0;
    for (size_t first=0,last;first<grid->count;first=last) {
        int z=grid->tiles[first].z;
        for (last=first+1;last<grid->count && grid->tiles[last].z==z;last++) {}
        for (int row=0;row<SEA_TILE_SIDE;row++) {
            QlcgSeaRun run={0};
            for (size_t i=first;i<last;i++) {
                const SeaTile *tile=grid->tiles+i;
                for (int column=0;column<SEA_TILE_SIDE;column++) {
                    int owner=(int)(tile->cells[row][column]&SEA_OWNER_MASK)-1,x=tile->x+column;
                    if (owner<0) continue;
                    if (run.length && run.faction==owner && run.x+run.length==x) run.length++;
                    else {
                        if (run.length) { if (runs) runs[count]=run; count++; }
                        run=(QlcgSeaRun){x,z+row,1,(uint16_t)owner};
                    }
                }
            }
            if (run.length) { if (runs) runs[count]=run; count++; }
        }
    }
    return count;
}

static bool store_runs(MacroWorld *w,SeaGrid *grid) {
    struct QlcgWaterClaims *claims=qlcg_water_claims_ensure(w);
    if (!claims) return false;
    if (grid->count) qsort(grid->tiles,grid->count,sizeof(*grid->tiles),tile_order);
    size_t count=collect_runs(grid,NULL);
    if (count>SIZE_MAX/sizeof(QlcgSeaRun)) return false;
    QlcgSeaRun *runs=count?malloc(count*sizeof(*runs)):NULL;
    if (count && !runs) return false;
    collect_runs(grid,runs);
    free(claims->sea);
    claims->sea=runs;
    claims->sea_count=count;
    claims->sea_seeded=true;
    qlcg_water_sea_index(claims);
    w->water_claim_revision++;
    return true;
}

bool qlcg_water_seed_sea(MacroWorld *w) {
    if (!w->opt.artificial_enabled || (w->water_claims && w->water_claims->sea_seeded)) return true;
    SeaFront front={0};
    int eligible=0;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active || !qlcg_water_sea_range(f->era)) continue;
        eligible++;
        for (int j=0;j<w->faction_count;j++) if (w->factions[j].active &&
            (strcmp(w->factions[j].uid,f->uid)<0 || (j<i && !strcmp(w->factions[j].uid,f->uid)))) front.rank[i]++;
    }
    SeaGrid grid={0};
    if (!eligible) return store_runs(w,&grid);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,10);
    size_t count;
    const QlcgChunkClaim *land=qlcg_claims_list(w,&count);
    bool ok=true;
    for (size_t i=0;i<count && ok;i++) {
        const QlcgChunkClaim *p=land+i;
        ok=seed_neighbors(w,&front,p->cx,p->cz,p->faction);
    }
    qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,60);
    int lanes=qlcg_batch_worker_lanes();
    QlcgFrameWorkers *workers=(ok && w->height && !(qlcg_world_flat(w) && w->planes) && lanes>1)
        ?qlcg_frame_workers_create_n(lanes):NULL;
    if (ok && w->districts && w->neighbors && w->jurisdiction) ok=gather_district_seeds(w,&front,workers,lanes);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,450);
    ok=ok && grow_sea(w,&grid,&front,workers,lanes);
    if (workers) qlcg_frame_workers_free(workers);
    free(grid.index);
    free(front.cells);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,960);
    ok=ok && store_runs(w,&grid);
    if (ok) qlcg_gen_progress_report(QLCG_GEN_STAGE_SEA,1000);
    free(grid.tiles);
    return ok;
}
