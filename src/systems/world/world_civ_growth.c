#include "world_civ_growth.h"
#include "world_civ_economy.h"
#include "world_civ_internal.h"
#include "world_road.h"
#include "world_claims.h"
#include "world_culture.h"
#include "world_lot.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

enum { CIV_ATTEMPTS = 64, CIV_CLAIMS = 8 };
typedef struct {
    int *cells;
    int head, count, capacity, flag;
} CivFrontier;
struct CivGrowthCache {
    unsigned char *seen;
    int cells;
    uint32_t revision;
    CivFrontier frontier[MAX_FACTIONS];
};

void qlcg_civ_growth_free(MacroWorld *w) {
    if (!w || !w->civ_growth) return;
    for (int f=0; f<MAX_FACTIONS; f++) free(w->civ_growth->frontier[f].cells);
    free(w->civ_growth->seen);
    free(w->civ_growth);
    w->civ_growth=NULL;
}

static bool enqueue(CivFrontier *q, int cell) {
    if (q->count==q->capacity) {
        int capacity=q->capacity?q->capacity*2:32;
        int *cells=malloc((size_t)capacity*sizeof(*cells));
        if (!cells) return false;
        for (int i=0; i<q->count; i++) cells[i]=q->cells[(q->head+i)%q->capacity];
        free(q->cells);
        q->cells=cells;
        q->capacity=capacity;
        q->head=0;
    }
    q->cells[(q->head+q->count++)%q->capacity]=cell;
    return true;
}

static int periods(double *progress,int before,int now,float rate,int days,int cap) {
    if (!isfinite(rate) || rate<=0 || now<=before) return 0;
    double total=*progress+((double)now-before)*rate/days;
    double completed=floor(total+1e-9);
    *progress=fmax(0,total-completed);
    return completed>=cap?cap:(int)completed;
}

static struct CivGrowthCache *cache_for(MacroWorld *w) {
    if (w->civ_growth && w->civ_growth->cells!=w->cell_count) qlcg_civ_growth_free(w);
    if (w->civ_growth && w->civ_growth->revision!=w->territory_revision) qlcg_civ_growth_free(w);
    for (int f=0; w->civ_growth && f<w->faction_count && f<MAX_FACTIONS; f++) {
        int flag=w->civ_growth->frontier[f].flag;
        if (flag>=0 && flag!=w->factions[f].flag_cell) qlcg_civ_growth_free(w);
    }
    if (!w->civ_growth) {
        struct CivGrowthCache *cache=calloc(1,sizeof(*cache));
        if (!cache) return NULL;
        cache->seen=calloc((size_t)w->cell_count,1);
        if (!cache->seen) { free(cache); return NULL; }
        cache->cells=w->cell_count;
        cache->revision=w->territory_revision;
        for (int f=0; f<MAX_FACTIONS; f++) cache->frontier[f].flag=-1;
        w->civ_growth=cache;
    }
    return w->civ_growth;
}

static bool cover_growth_deficit(MacroWorld *w,TerritoryFaction *tf,bool expand,int day) {
    int nf=0,nm=0;
    bool need=expand?qlcg_civ_expand_shortfall(w,tf,&nf,&nm):qlcg_civ_upgrade_shortfall(w,tf,&nf,&nm);
    if (!need) return false;
    if (qlcg_civ_player_is_leader(w,tf)) {
        qlcg_civ_request_deficit(w,tf,expand?CIV_DEFICIT_EXPAND:CIV_DEFICIT_UPGRADE,nf,nm,0,day);
        return false;
    }
    return qlcg_civ_warehouse_convert_deficit(w,tf,nf,nm,0,true);
}

bool qlcg_civ_growth_step(MacroWorld *w, int previous_day, int current_day) {
    if (!w->civ_economy && !qlcg_civ_economy_update(w,previous_day,previous_day,false)) return false;
    bool changed=false;
    bool housing_due[MAX_FACTIONS]={false};
    struct CivGrowthCache *cache=NULL;
    for (int f=0; f<w->faction_count && f<MAX_FACTIONS; f++) {
        TerritoryFaction *tf=&w->factions[f];
        if (!tf->active) continue;
        if(!tf->is_player && current_day>previous_day && w->opt.natural_evolution>0 &&
           (current_day-previous_day>=7 || ((unsigned)current_day+(unsigned)f)%7u<(unsigned)(current_day-previous_day)) &&
           qlcg_road_ai_build(w,tf,current_day)) changed=true;
        float efficiency=qlcg_civ_labor_efficiency(w,tf)*qlcg_civ_economy_labor_scale(w,tf);
        const QlcgCulture *culture=qlcg_culture_for_faction(w,tf);
        float willingness=culture?.5f+culture->expansion_willingness*.01f:1.f;
        int claims=periods(&tf->claim_progress,previous_day,current_day,w->opt.natural_expansion*efficiency*willingness,12,CIV_CLAIMS);
        int levels=periods(&tf->upgrade_progress,previous_day,current_day,w->opt.natural_evolution*efficiency,60,4);
        housing_due[f]=(claims || levels) && !tf->is_player;
        for (int step=0;step<levels && tf->level<QLCG_CIV_LEVEL_MAX;step++) {
            int blk=qlcg_civ_economy_upgrade_block(w,tf);
            if ((blk==CIV_BLOCK_FOOD || blk==CIV_BLOCK_MATERIALS)) cover_growth_deficit(w,tf,false,current_day);
            if (!qlcg_civ_economy_pay_upgrade(w,tf)) break;
            tf->level++;changed=true;
            if (tf->level==4) qlcg_culture_evolve(w,tf);
        }
        if(w->chunk_claims) {
            for(int step=0;step<claims;step++) {
                int blk=qlcg_civ_economy_expand_block(w,tf);
                if (blk!=CIV_BLOCK_NONE && blk!=CIV_BLOCK_FOOD && blk!=CIV_BLOCK_MATERIALS) break;
                QlcgCivExpansion claim;
                if (!qlcg_civ_expansion_candidate(w,tf,&claim)) break;
                if (blk!=CIV_BLOCK_NONE && !cover_growth_deficit(w,tf,true,current_day)) break;
                if (!qlcg_civ_expansion_commit(&claim,tf,false)) break;
                if (!claim.water.key.kind) changed=true;
            }
            continue;
        }
        if (claims && !cache) cache=cache_for(w);
        if (!claims || !cache) continue;
        CivFrontier *q=&cache->frontier[f];
        int flag=tf->flag_cell;
        if (flag<0 || flag>=w->cell_count || w->claim_faction[flag]!=f) continue;
        if (q->flag!=flag) {
            q->head=q->count=0;
            q->flag=flag;
            if (!enqueue(q,flag)) continue;
            cache->seen[flag]=(unsigned char)(f+1);
        }
        int remaining=claims;
        bool expansion_blocked=false;
        for (int attempt=0; attempt<CIV_ATTEMPTS && q->count && remaining>0; attempt++) {
            int cell=q->cells[q->head];
            q->head=(q->head+1)%q->capacity;
            q->count--;
            if (w->claim_faction[cell]!=f) continue;
            bool retry=false;
            for (int k=0; k<8; k++) {
                int nb=w->neighbors[cell*8+k];
                if (nb<0 || nb>=w->cell_count) continue;
                int owner=w->claim_faction[nb];
                if (owner==f && cache->seen[nb]!=(unsigned char)(f+1)) {
                    if (enqueue(q,nb)) cache->seen[nb]=(unsigned char)(f+1);
                } else if (owner<0 && !w->water[nb]) {
                    if (!remaining || expansion_blocked) { retry=true; continue; }
                    int blk=qlcg_civ_economy_expand_block(w,tf);
                    if (blk==CIV_BLOCK_FOOD || blk==CIV_BLOCK_MATERIALS) {
                        if (cover_growth_deficit(w,tf,true,current_day)) blk=qlcg_civ_economy_expand_block(w,tf);
                    }
                    if (blk!=CIV_BLOCK_NONE) {
                        expansion_blocked=true;retry=true;continue;
                    }
                    if (!enqueue(q,nb)) { retry=true; continue; }
                    if (!qlcg_civ_economy_pay_expand(w,tf)) continue;
                    w->claim_faction[nb]=(int16_t)f;
                    w->claim_type[nb]=1;
                    cache->seen[nb]=(unsigned char)(f+1);
                    remaining--;
                    changed=true;
                }
            }
            if (retry) enqueue(q,cell);
        }
    }
    for(int f=0;f<w->faction_count && f<MAX_FACTIONS;f++) if(housing_due[f] && w->factions[f].level>=4) {
        uint32_t seed=qlcg_hash_u32(w->opt.seed^qlcg_hash_str(w->factions[f].uid)^(uint32_t)current_day);
        if(qlcg_lot_build_manor(w,w->factions+f,seed)) changed=true;
    }
    if (w->civ_growth && w->civ_growth->revision==w->territory_revision)
        w->civ_growth->revision=w->territory_revision+(changed?1u:0u);
    return changed;
}
