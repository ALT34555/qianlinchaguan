/* 由社区中心推导陆地归属 */
#include "world_town.h"
#include "world_polity.h"
#include "world_civ_habitat.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

static bool terrain_jurisdictions(MacroWorld *w,int target,const QlcgCivRegions *regions) {
    int n=w->cell_count;
    if (n<=0 || !w->neighbors || !w->lengths) return false;
    int16_t *owner=malloc((size_t)n*sizeof(*owner));
    float start_cost[MAX_FACTIONS];
    MinHeap front;
    qlcg_heap_init(&front,n);
    if (!owner || !front.nodes || !front.keys) {
        free(owner);qlcg_heap_free(&front);return false;
    }
    for (int i=0;i<n;i++) owner[i]=-1;
    float side=w->circumference/w->columns;
    for (int f=0;f<w->faction_count;f++) {
        const TerritoryFaction *flag=w->factions+f;
        int cell=flag->flag_cell;
        if (!qlcg_faction_has_territory(flag) || cell<0 || cell>=n) continue;
        int tier=qlcg_civ_tier(qlcg_civ_region_at(w,cell,regions).score);
        float wx,wz;
        qlcg_world_cell_center(w,cell,&wx,&wz);
        float dx=remainderf(flag->wx-wx,w->circumference)/side,dz=(flag->wz-wz)/side;
        float start=(float)tier*.7f+hypotf(dx,dz);
        start_cost[f]=start;
        if (owner[cell]<0 || start<start_cost[owner[cell]]) owner[cell]=(int16_t)f;
    }
    int land=0;
    for (int f=0;f<w->faction_count;f++) {
        int cell=w->factions[f].flag_cell;
        if (cell<0 || cell>=n || owner[cell]!=f) continue;
        qlcg_heap_push(&front,cell,start_cost[f]);
        land+=w->water[cell]!=1 && w->water[cell]!=2;
    }
    int cell;
    float arrival;
    while ((w->opt.civ_degree==9 || land<target) && qlcg_heap_pop(&front,&cell,&arrival)) {
        if (owner[cell]<-1) {
            owner[cell]=(int16_t)(-2-owner[cell]);
            land+=w->water[cell]!=1 && w->water[cell]!=2;
            if (w->opt.civ_degree<9 && land>=target) break;
        }
        for (int dir=0;dir<8;dir++) {
            int edge=cell*8+dir,next=w->neighbors[edge];
            if (next<0 || owner[next]!=-1) continue;
            bool water=w->water[next]==1 || w->water[next]==2;
            float relief=fminf(2.f,fabsf(w->height[next]-w->height[cell])/350.f);
            float step=fmaxf(.08f,w->lengths[edge]/side)*(water?3.5f:1.f+relief);
            owner[next]=(int16_t)(-2-owner[cell]);
            qlcg_heap_push(&front,next,arrival+step);
        }
    }
    for (int i=0;i<front.size;i++) {
        int pending=front.nodes[i];
        if (owner[pending]<-1) owner[pending]=-1;
    }
    qlcg_heap_free(&front);free(w->jurisdiction);
    w->jurisdiction=owner;w->jurisdiction_revision++;
    return true;
}

static bool assign_jurisdictions(MacroWorld *w,const QlcgCivRegions *regions) {
    if (w->opt.initial_civ_limit<=QLCG_CIV_LEGACY_CONTINUOUS && w->opt.civ_degree>0 && w->faction_count>0) {
        int target=(int)lround(w->generated_land_cells*qlcg_civ_coverage(&w->opt)/100.);
        return terrain_jurisdictions(w,target,regions);
    }
    if (w->opt.civ_degree<=5) {
        if (w->jurisdiction) {free(w->jurisdiction);w->jurisdiction=NULL;w->jurisdiction_revision++;}
        return true;
    }
    if (w->opt.initial_civ_limit==QLCG_CIV_USE_SITE_AREA) return terrain_jurisdictions(w,(w->generated_land_cells*(w->opt.civ_degree-5)+3)/4,regions);
    size_t count=(size_t)w->cell_count;
    if (!count || !w->neighbors) return false;
    int16_t *owners=malloc(count*sizeof(*owners));
    int *queue=malloc(count*sizeof(*queue));
    if (!owners || !queue) {free(owners);free(queue);return false;}
    for (int i=0;i<w->cell_count;i++) owners[i]=-1;
    int end=0,land=0;
    int target=(w->generated_land_cells*(w->opt.civ_degree-5)+3)/4;
    for (int f=0;f<w->faction_count;f++) {
        const TerritoryFaction *flag=w->factions+f;
        int cell=flag->flag_cell;
        if (!qlcg_faction_has_territory(flag) || cell<0 || cell>=w->cell_count || owners[cell]>=0) continue;
        owners[cell]=(int16_t)f;queue[end++]=cell;
        land+=w->water[cell]!=1 && w->water[cell]!=2;
    }
    for (int i=0;i<end && (w->opt.civ_degree==9 || land<target);i++) {
        int cell=queue[i];
        for (int dir=0;dir<4;dir++) {
            int next=w->neighbors[cell*8+dir];
            if (next<0 || owners[next]>=0) continue;
            bool dry=w->water[next]!=1 && w->water[next]!=2;
            owners[next]=owners[cell];queue[end++]=next;
            land+=dry;
            if (w->opt.civ_degree<9 && land>=target) break;
        }
    }
    free(queue);free(w->jurisdiction);
    w->jurisdiction=owners;w->jurisdiction_revision++;
    return true;
}

bool qlcg_polity_jurisdictions(MacroWorld *w) {
    return qlcg_polity_jurisdictions_with_regions(w,w->creator_regions);
}

bool qlcg_polity_jurisdictions_with_regions(MacroWorld *w,const QlcgCivRegions *regions) {
    if (!assign_jurisdictions(w,regions)) return false;
    for (int i=0;w->annex_owners && w->jurisdiction && i<w->cell_count;i++) {
        int owner=(int)w->annex_owners[i]-1;
        if ((unsigned)owner<(unsigned)w->faction_count && qlcg_faction_has_territory(w->factions+owner))
            w->jurisdiction[i]=(int16_t)owner;
    }
    return qlcg_district_build(w,regions);
}
