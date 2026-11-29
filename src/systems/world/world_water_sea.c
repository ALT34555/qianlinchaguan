#include "world_water_claims_internal.h"
#include "surface_detail.h"
#include "surface_islands.h"
#include "surface_macro.h"
#include "surface_worker.h"
#include "world_claims.h"
#include "world_town.h"
#include "core/frame_workers.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SEA_TILE_SIDE=8, SEA_OWNER_MASK=4095, SEA_REACH_SHIFT=12, SEA_DRY=1<<SEA_REACH_SHIFT };
_Static_assert(MAX_FACTIONS<=SEA_OWNER_MASK,"sea tile owner field");
typedef struct { int x,z; uint16_t faction,rank; } SeaCell;
typedef struct {
    SeaCell *cells;
    size_t count,capacity;
    uint16_t rank[MAX_FACTIONS];
} SeaFront;
typedef struct { int x,z; uint16_t cells[SEA_TILE_SIDE][SEA_TILE_SIDE]; } SeaTile;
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

static uint16_t *sea_grid_cell(SeaGrid *grid,int x,int z) {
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
        if (qlcg_claims_canonical(w,&nx,nz) && qlcg_water_coast_height(w,nx,nz)<-.02f &&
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

static bool coast_trace(const MacroWorld *w,const MacroWorld *surface,SeaFront *front,SeaRect r,float samples[3][3]) {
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
            a[i][0]=samples[i][0]; a[i][2]=b[i][0]=samples[i][1]; b[i][2]=samples[i][2];
            a[i][1]=half>1?qlcg_water_coast_height(surface,r.x+half/2,zs[i]):a[i][0];
            b[i][1]=r.width-half>1?qlcg_water_coast_height(surface,r.x+half+(r.width-half)/2,zs[i]):b[i][0];
        }
        return coast_trace(w,surface,front,(SeaRect){r.x,r.z,half,r.height},a) &&
            coast_trace(w,surface,front,(SeaRect){r.x+half,r.z,r.width-half,r.height},b);
    }
    int half=r.height/2;
    int xs[]={r.x,r.x+r.width/2,r.x+r.width};
    for (int i=0;i<3;i++) {
        a[0][i]=samples[0][i]; a[2][i]=b[0][i]=samples[1][i]; b[2][i]=samples[2][i];
        a[1][i]=half>1?qlcg_water_coast_height(surface,xs[i],r.z+half/2):a[0][i];
        b[1][i]=r.height-half>1?qlcg_water_coast_height(surface,xs[i],r.z+half+(r.height-half)/2):b[0][i];
    }
    return coast_trace(w,surface,front,(SeaRect){r.x,r.z,r.width,half},a) &&
        coast_trace(w,surface,front,(SeaRect){r.x,r.z+half,r.width,r.height-half},b);
}

static bool gather_coast(const MacroWorld *w,const MacroWorld *surface,SeaFront *front,SeaRect r) {
    float samples[3][3];
    int xs[]={r.x,r.x+r.width/2,r.x+r.width},zs[]={r.z,r.z+r.height/2,r.z+r.height};
    for (int j=0;j<3;j++) for (int i=0;i<3;i++) samples[j][i]=qlcg_water_coast_height(surface,xs[i],zs[j]);
    return coast_trace(w,surface,front,r,samples);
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

static bool gather_district_coast(const MacroWorld *w,const MacroWorld *surface,SeaFront *front,int lane,int lanes) {
    int side=w->opt.chunks_per_cell;
    for (int row=lane;row<w->rows;row+=lanes) for (int col=0;col<w->columns;col++) {
        int cell=row*w->columns+col;
        if (!coastal_cell(w,cell) || !near_eligible_land(w,cell)) continue;
        int x=col*side-w->columns*side/2,z=row*side-w->rows*side/2;
        if (!gather_coast(w,surface,front,(SeaRect){x,z,side,side})) return false;
    }
    return true;
}

typedef struct {
    const MacroWorld *world;
    SeaFront fronts[QLCG_FRAME_LANES];
    bool ready[QLCG_FRAME_LANES];
} SeaCoastBatch;

static void gather_coast_lane(void *context,int lane) {
    SeaCoastBatch *batch=context;
    QlcgSurfaceWorker *worker=NULL;
    const MacroWorld *surface=qlcg_surface_worker_begin(&worker,batch->world);
    if (surface) {
        bool ok=gather_district_coast(batch->world,surface,batch->fronts+lane,lane,QLCG_FRAME_LANES);
        batch->ready[lane]=qlcg_surface_worker_end(&worker) && ok;
    }
    qlcg_surface_worker_free(worker);
}

static bool gather_district_seeds(const MacroWorld *w,SeaFront *front) {
    if (w->opt.chunks_per_cell<128 || !w->height || (qlcg_world_flat(w) && w->planes))
        return gather_district_coast(w,w,front,0,1);
    QlcgFrameWorkers *workers=qlcg_frame_workers_create();
    if (!workers) return gather_district_coast(w,w,front,0,1);
    SeaCoastBatch batch={.world=w};
    for (int i=0;i<QLCG_FRAME_LANES;i++) memcpy(batch.fronts[i].rank,front->rank,sizeof(front->rank));
    qlcg_frame_workers_run(workers,gather_coast_lane,&batch,QLCG_FRAME_LANES);
    qlcg_frame_workers_free(workers);
    bool ok=true;
    for (int i=0;i<QLCG_FRAME_LANES;i++) {
        SeaFront *local=batch.fronts+i;
        if (ok && !batch.ready[i]) ok=gather_district_coast(w,w,front,i,QLCG_FRAME_LANES);
        else for (size_t j=0;j<local->count && ok;j++) ok=push(front,local->cells[j]);
        free(local->cells);
    }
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

static bool sea_reached(const MacroWorld *w,SeaGrid *grid,SeaCell p,int remaining,bool seed,bool *extend) {
    uint16_t *cell=sea_grid_cell(grid,p.x,p.z);
    if (!cell) return false;
    *extend=false;
    int owner=*cell&SEA_OWNER_MASK;
    if (*cell==SEA_DRY || (owner && (*cell>>SEA_REACH_SHIFT)>=remaining)) return true;
    if (!owner && !seed && qlcg_water_coast_height(w,p.x,p.z)>=-.02f) {
        *cell=SEA_DRY;
        return true;
    }
    /* 先到先占，后到仍可再延伸 */
    *cell=(uint16_t)((owner?owner:p.faction+1)|(remaining<<SEA_REACH_SHIFT));
    *extend=remaining>0;
    return true;
}

static bool prepare_seeds(const MacroWorld *w,SeaGrid *grid,SeaFront *front) {
    if (front->count) qsort(front->cells,front->count,sizeof(*front->cells),seed_order);
    size_t seeds=front->count;
    front->count=0;
    for (size_t i=0;i<seeds;i++) {
        SeaCell seed=front->cells[i];
        int remaining=qlcg_water_sea_range(w->factions[seed.faction].era)-1;
        bool extend;
        if (!sea_reached(w,grid,seed,remaining,true,&extend)) return false;
        if (extend) front->cells[front->count++]=seed;
    }
    return true;
}

static bool grow_sea(const MacroWorld *w,SeaGrid *grid,SeaFront *front) {
    if (!prepare_seeds(w,grid,front)) return false;
    SeaFront next={0};
    bool ok=true;
    for (int step=2;front->count && ok;step++) {
        for (size_t i=0;i<front->count && ok;i++) {
            SeaCell p=front->cells[i];
            int remaining=qlcg_water_sea_range(w->factions[p.faction].era)-step;
            for (int k=0;k<4 && ok;k++) {
                SeaCell q={p.x+qlcg_claim_directions[k][0],p.z+qlcg_claim_directions[k][1],p.faction,p.rank};
                if (!qlcg_claims_canonical(w,&q.x,q.z)) continue;
                bool extend;
                ok=sea_reached(w,grid,q,remaining,false,&extend) && (!extend || push(&next,q));
            }
        }
        SeaCell *cells=front->cells;
        size_t capacity=front->capacity;
        front->cells=next.cells; front->capacity=next.capacity; front->count=next.count;
        next.cells=cells; next.capacity=capacity; next.count=0;
    }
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
                    int owner=(tile->cells[row][column]&SEA_OWNER_MASK)-1,x=tile->x+column;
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
    size_t count;
    const QlcgChunkClaim *land=qlcg_claims_list(w,&count);
    bool ok=true;
    for (size_t i=0;i<count && ok;i++) {
        const QlcgChunkClaim *p=land+i;
        ok=seed_neighbors(w,&front,p->cx,p->cz,p->faction);
    }
    if (ok && w->districts && w->neighbors && w->jurisdiction) ok=gather_district_seeds(w,&front);
    ok=ok && grow_sea(w,&grid,&front);
    free(grid.index);
    free(front.cells);
    ok=ok && store_runs(w,&grid);
    free(grid.tiles);
    return ok;
}
