#include "world_town.h"
#include "systems/world/water/world_water_claims.h"
#include "world_claims.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/world_polity.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double angle,scale; } AreaBand;

struct QlcgDistricts {
    int16_t *heads;
    int16_t next[MAX_FACTIONS];
    uint64_t chunks[MAX_FACTIONS];
    double habitable[MAX_FACTIONS],area[MAX_FACTIONS];
    int frontier[MAX_FACTIONS];
    AreaBand chunk_band;
};

static int local_cell(const MacroWorld *w,int x,int z) {
    int side=w->opt.chunks_per_cell;
    return ((z+w->rows*side/2)/side)*w->columns+(x+w->columns*side/2)/side;
}
static int nearest(const MacroWorld *w,int head,int x,int z) {
    int best=-1;
    int64_t distance=INT64_MAX;
    for (int id=head;id>=0;id=w->districts->next[id]) {
        const TerritoryFaction *f=w->factions+id;
        int64_t dx=x-f->cx,dz=z-f->cz,d=dx*dx+dz*dz;
        if (d<distance || (d==distance && strcmp(f->uid,w->factions[best].uid)<0)) {
            best=id;distance=d;
        }
    }
    return best;
}
int qlcg_district_shared_first(const MacroWorld *w,int cell) {
    if (!w->districts) return -1;
    int head=w->districts->heads[cell];
    return head>=0 && w->districts->next[head]>=0?head:-1;
}
int qlcg_district_shared_next(const MacroWorld *w,int id) {return w->districts->next[id];}
int qlcg_district_base_owner(const MacroWorld *w,int cell,int x,int z) {
    if (!w || !w->jurisdiction || (unsigned)cell>=(unsigned)w->cell_count ||
        w->water[cell]==1 || w->water[cell]==2) return -1;
    int id=w->jurisdiction[cell];
    if ((unsigned)id>=(unsigned)w->faction_count || !qlcg_faction_has_territory(w->factions+id)) return -1;
    if (w->districts) {
        int head=w->districts->heads[cell];
        if (head>=0 && w->districts->next[head]>=0) return nearest(w,head,x,z);
    }
    return id;
}
int qlcg_district_owner(const MacroWorld *w,int x,int z) {
    if (!w || !qlcg_claims_canonical(w,&x,z)) return -1;
    const QlcgChunkClaim *claim=qlcg_claims_at(w,x,z);
    if (claim) return claim->faction;
    if (!w->districts || w->opt.chunks_per_cell<=0 || qlcg_claims_vacant(w,x,z)) return -1;
    return qlcg_district_base_owner(w,local_cell(w,x,z),x,z);
}
void qlcg_district_free(MacroWorld *w) {
    if (w->districts) {free(w->districts->heads);free(w->districts);w->districts=NULL;}
}
static void allot(struct QlcgDistricts *d,int id,int64_t chunks,double area,double km) {
    d->chunks[id]+=chunks;
    d->area[id]+=chunks*area;d->habitable[id]+=chunks*km;
}
static void share_row(MacroWorld *w,int head,int x0,int x1,int z,double area,double km) {
    while (x0<x1) {
        int id=nearest(w,head,x0,z),end=x1;
        if (nearest(w,head,x1-1,z)!=id) {
            int lo=x0+1,hi=x1-1;
            while (lo<hi) {
                int mid=lo+(hi-lo)/2;
                if (nearest(w,head,mid,z)==id) lo=mid+1;else hi=mid;
            }
            end=lo;
        }
        allot(w->districts,id,end-x0,area,km);
        x0=end;
    }
}
static AreaBand area_band(const MacroWorld *w,int rows) {
    if (qlcg_world_flat(w)) return (AreaBand){0};
    double a=3.141592653589793/rows;
    return (AreaBand){a,2*sin(.5*a)/a};
}
static double chunk_area(AreaBand band,int row) {
    double km=CHUNK_SIZE*CHUNK_SIZE*1e-6;
    if (!band.angle) return km;
    return km*cos(band.angle*(row+.5)-3.141592653589793*.5)*band.scale;
}
static double habitat(const MacroWorld *w,int cell,const QlcgCivRegions *regions) {
    QlcgCivRegion r=qlcg_civ_region_at(w,cell,regions);
    return (r.weight*.25)*fmax(0.,fmin(1.,r.score/100.));
}
static void transfer(MacroWorld *w,int x,int z,int from,int to,const QlcgCivRegions *regions) {
    if (!w->districts || from==to) return;
    int rows=w->rows*w->opt.chunks_per_cell,cell=local_cell(w,x,z);
    double area=chunk_area(w->districts->chunk_band,z+rows/2),km=area*habitat(w,cell,regions);
    if (from>=0) allot(w->districts,from,-1,area,km);
    if (to>=0) allot(w->districts,to,1,area,km);
}
void qlcg_district_transfer(MacroWorld *w,int x,int z,int from,int to) {
    transfer(w,x,z,from,to,w->creator_regions);
    if (from!=to) qlcg_water_shore_changed(w,x,z);
}
static void claim_change(MacroWorld *w,int x,int z,int id,int delta,const QlcgCivRegions *regions) {
    if (!w->districts) return;
    int base=qlcg_district_base_owner(w,local_cell(w,x,z),x,z);
    transfer(w,x,z,delta>0?base:id,delta>0?id:base,regions);
}
void qlcg_district_claim_change(MacroWorld *w,int x,int z,int id,int delta) {
    claim_change(w,x,z,id,delta,w->creator_regions);
    qlcg_water_shore_changed(w,x,z);
}
bool qlcg_district_build(MacroWorld *w,const QlcgCivRegions *regions) {
    qlcg_district_free(w);
    qlcg_water_district_changed(w);
    if (w->opt.initial_civ_limit!=QLCG_CIV_CONTINUOUS || !w->jurisdiction || !w->faction_count) return true;
    struct QlcgDistricts *d=calloc(1,sizeof(*d));
    if (!d) return false;
    d->heads=malloc((size_t)w->cell_count*sizeof(*d->heads));
    if (!d->heads) {free(d);return false;}
    w->districts=d;
    memset(d->heads,0xff,(size_t)w->cell_count*sizeof(*d->heads));
    memset(d->frontier,0xff,sizeof(d->frontier));
    for (int i=0;i<w->faction_count;i++) if (qlcg_faction_has_territory(w->factions+i)) {
        int cell=w->factions[i].flag_cell;
        d->next[i]=d->heads[cell];d->heads[cell]=(int16_t)i;
    }
    int side=w->opt.chunks_per_cell,rows=w->rows*side;
    AreaBand macro_band=area_band(w,w->rows);
    d->chunk_band=area_band(w,rows);
    double area=0;
    for (int cell=0;cell<w->cell_count;cell++) {
        if (cell%w->columns==0) area=chunk_area(macro_band,cell/w->columns);
        int id=w->jurisdiction[cell],head=d->heads[cell];
        if ((unsigned)id>=(unsigned)w->faction_count || w->water[cell]==1 || w->water[cell]==2) continue;
        double weight=habitat(w,cell,regions);
        if (head<0 || d->next[head]<0) allot(d,id,(int64_t)side*side,area,area*weight);
        else {
            int x=(cell%w->columns-w->columns/2)*side,z=(cell/w->columns-w->rows/2)*side;
            for (int j=0;j<side;j++) {
                double band=chunk_area(d->chunk_band,z+j+rows/2);
                share_row(w,head,x,x+side,z+j,band,band*weight);
            }
        }
        if (d->frontier[id]<0 && w->opt.civ_degree<9) for (int k=0;k<4;k++) {
            int n=w->neighbors[cell*8+k];
            if (n>=0 && w->jurisdiction[n]<0 && w->water[n]!=1 && w->water[n]!=2) {d->frontier[id]=cell;break;}
        }
    }
    size_t count;
    const QlcgChunkClaim *claims=qlcg_claims_list(w,&count);
    for (size_t i=0;i<count;i++) claim_change(w,claims[i].cx,claims[i].cz,claims[i].faction,1,regions);
    const QlcgVacancy *vacant=qlcg_claims_vacancies(w,&count);
    for (size_t i=0;i<count;i++) claim_change(w,vacant[i].cx,vacant[i].cz,-1,1,regions);
    return true;
}
bool qlcg_district_index(MacroWorld *w) {return qlcg_district_build(w,w->creator_regions);}
double qlcg_district_area(const MacroWorld *w,int id) {
    return w->districts?w->districts->area[id]:qlcg_claims_count(w,id)*CHUNK_SIZE*CHUNK_SIZE*1e-6;
}
double qlcg_district_habitable(const MacroWorld *w,int id) {return w->districts?w->districts->habitable[id]:0.;}
uint64_t qlcg_district_chunks(const MacroWorld *w,int id) {
    return w->districts?w->districts->chunks[id]:(uint64_t)qlcg_claims_count(w,id);
}
bool qlcg_district_frontier(const MacroWorld *w,int id,int *tx,int *tz) {
    if (!w->districts) return false;
    int cell=w->districts->frontier[id],side=w->opt.chunks_per_cell;
    if (cell<0) return false;
    int left=(cell%w->columns-w->columns/2)*side,top=(cell/w->columns-w->rows/2)*side;
    /* 有腾退地时保留边缘逐块检查 */
    size_t vacancies;
    qlcg_claims_vacancies(w,&vacancies);
    unsigned edges=0;
    for (int k=0;k<4;k++) {
        int dx=qlcg_claim_directions[k][0],dz=qlcg_claim_directions[k][1];
        int x=left+dx*side,z=top+dz*side;
        if (!qlcg_claims_canonical(w,&x,z)) continue;
        int neighbor=local_cell(w,x,z),owner=w->jurisdiction[neighbor];
        if (!vacancies && (unsigned)owner<(unsigned)w->faction_count && w->factions[owner].active &&
            w->water[neighbor]!=1 && w->water[neighbor]!=2) continue;
        edges|=1u<<k;
    }
    if (!edges) return false;
    for (int j=0;j<side;j++) for (int k=0;k<4;k++) {
        if (!(edges&(1u<<k))) continue;
        int dx=qlcg_claim_directions[k][0],dz=qlcg_claim_directions[k][1];
        int x=left+(dx<0?0:dx>0?side-1:j),z=top+(dz<0?0:dz>0?side-1:j);
        if (qlcg_district_owner(w,x,z)!=id) continue;
        x+=dx;z+=dz;
        if (qlcg_claims_canonical(w,&x,z) && qlcg_district_owner(w,x,z)<0 && qlcg_claims_land(w,x,z)) {
            *tx=x;*tz=z;return true;
        }
    }
    return false;
}
QlcgDistrictTotal qlcg_district_total(const MacroWorld *w,const TerritoryFaction *root) {
    QlcgDistrictTotal total={0};
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!qlcg_faction_has_territory(f)) continue;
        if (root) {
            const TerritoryFaction *p=f;
            while (p!=root && p->depth>root->depth && (unsigned)p->polity_parent<(unsigned)w->faction_count)
                p=w->factions+p->polity_parent;
            if (p!=root) continue;
        }
        total.chunks+=qlcg_district_chunks(w,i);total.area_km2+=qlcg_district_area(w,i);
        total.population+=f->placeholder_population+qlcg_civ_npc_count(w,f);
    }
    return total;
}
QlcgDistrictTotal qlcg_world_district_total(const MacroWorld *w) {
    if (!w->planes) return qlcg_district_total(w,NULL);
    QlcgDistrictTotal total={0};
    for (size_t i=0;i<w->planes->count;i++) {
        QlcgDistrictTotal tile=qlcg_district_total(w->planes->items[i],NULL);
        total.population+=tile.population;total.chunks+=tile.chunks;total.area_km2+=tile.area_km2;
    }
    return total;
}
