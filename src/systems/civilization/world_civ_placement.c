/* 社区中心选址与档位配额 */
#include "world_civ_placement.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/world/surface/surface_sample.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

float qlcg_civ_habitability(const MacroWorld *w,int cell) {
    return qlcg_civ_climate_score(w,cell)+(w->river_width[cell]>6.f?28.f:0.f);
}

static int lower_z(const MacroWorld *w,const QlcgCivPlacement *placement,int count,int64_t z) {
    int lo=0,hi=count;
    while (lo<hi) {
        int mid=lo+(hi-lo)/2;
        if (w->factions[placement->by_z[mid]].cz<z) lo=mid+1;
        else hi=mid;
    }
    return lo;
}

static void index_flag(const MacroWorld *w,QlcgCivPlacement *placement,int id) {
    int at=lower_z(w,placement,id,w->factions[id].cz);
    uint16_t *slots=placement->by_z+at;
    memmove(slots+1,slots,(size_t)(id-at)*sizeof(*slots));
    *slots=(uint16_t)id;
}

void qlcg_civ_placement_init(const MacroWorld *w,QlcgCivPlacement *placement,QlcgFlagSurvey *survey) {
    placement->survey=survey;
    for (int id=0;id<w->faction_count;id++) index_flag(w,placement,id);
}

static bool too_near(const MacroWorld *w,const QlcgCivPlacement *placement,int cx,int cz,int gap) {
    if (!gap) return false;
    int64_t gap_sq=(int64_t)gap*gap,end=(int64_t)cz+gap;
    int start=lower_z(w,placement,w->faction_count,(int64_t)cz-gap+1);
    for (int i=start;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+placement->by_z[i];
        if (f->cz>=end) break;
        if (qlcg_chunk_distance_sq(w,cx,cz,f->cx,f->cz)<gap_sq) return true;
    }
    return false;
}

bool qlcg_civ_try_site(MacroWorld *w,int cell,int cx,int cz,int gap,QlcgCivPlacement *placement) {
    QlcgCivGeneration *gen=&w->civ_generation;
    if (w->faction_count>=MAX_FACTIONS) return false;
    if (too_near(w,placement,cx,cz,gap)) {gen->rejected_spacing++;return false;}
    if (!qlcg_claims_land(w,cx,cz)) {gen->rejected_water++;return false;}
    if (w->opt.initial_civ_limit==QLCG_CIV_CONTINUOUS) {
        SurfaceMapPoint at;
        qlcg_sample_surface_detail_map(w,(cx+.5)*CHUNK_SIZE,(cz+.5)*CHUNK_SIZE,&at);
        if (!isfinite(at.h) || at.h<=at.wl+.02f) {gen->rejected_water++;return false;}
    }
    if (qlcg_claims_at(w,cx,cz)) {gen->rejected_claims++;return false;}
    bool gentle=placement->survey?qlcg_natural_center_terrain_cached(w,cx,cz,placement->survey):
        qlcg_natural_center_terrain(w,cx,cz);
    if (!gentle) {gen->rejected_slope++;return false;}
    int id=w->faction_count;
    TerritoryFaction flag={.active=true,.id=id,.flag_cell=cell,.cx=cx,.cz=cz,
                           .wx=(cx+.5f)*CHUNK_SIZE,.wz=(cz+.5f)*CHUNK_SIZE};
    if (!qlcg_civ_claim_initial(w,&flag,"initial",NULL)) {gen->rejected_claims++;return false;}
    w->factions[id]=flag;
    index_flag(w,placement,id);
    w->faction_count++;
    gen->placed++;
    qlcg_claims_refresh_center_cell(w,cell);
    return true;
}

void qlcg_civ_era_quotas(uint32_t seed,int era,int placed,int quotas[QLCG_CIV_FUTURE+1]) {
    for (int k=0;k<=QLCG_CIV_FUTURE;k++) quotas[k]=0;
    if (era<QLCG_CIV_PRIMITIVE || era>QLCG_CIV_FUTURE || placed<=0) return;
    double ratio=.5+.25*((double)qlcg_hash_u32(seed^0x65726173u)/UINT32_MAX);
    double weights[QLCG_CIV_FUTURE+1],weight=1.,total=0.;
    for (int k=era;k>0;k--) {weights[k]=weight;total+=weight;weight*=ratio;}
    int left=placed;
    for (int k=1;k<=era;k++) {
        double share=placed*weights[k]/total;
        quotas[k]=(int)share;
        weights[k]=share-quotas[k];
        left-=quotas[k];
    }
    while (left>0) {
        int best=era;
        for (int k=era-1;k>0;k--) if (weights[k]>weights[best]) best=k;
        quotas[best]++;
        weights[best]=-1.;
        left--;
    }
    int top_min=(placed+4)/5, top_two_min=(placed+1)/2;
    for (int k=1;k<era;k++) {
        int take=qlcg_clampi(top_min-quotas[era],0,quotas[k]);
        quotas[k]-=take;
        quotas[era]+=take;
    }
    for (int k=1;k<era-1;k++) {
        int take=qlcg_clampi(top_two_min-quotas[era]-quotas[era-1],0,quotas[k]);
        quotas[k]-=take;
        quotas[era-1]+=take;
    }
}

void qlcg_civ_assign_eras(MacroWorld *w,int first) {
    int upper=w->opt.civ_era,placed=w->civ_generation.placed;
    int quotas[QLCG_CIV_FUTURE+1];
    qlcg_civ_era_quotas(w->opt.seed,upper,placed,quotas);
    uint8_t eras[QLCG_CIV_INITIAL_MAX];
    int n=0;
    for (int era=upper;era>0;era--) for (int j=0;j<quotas[era];j++) eras[n++]=(uint8_t)era;
    uint32_t rng=w->opt.seed^0x74696572u;
    for (int i=n-1;i>QLCG_CIV_MIN_ROOTS;i--) {
        int j=QLCG_CIV_MIN_ROOTS+(int)(qlcg_hash_u32(++rng)%(unsigned)(i-QLCG_CIV_MIN_ROOTS+1));
        uint8_t swap=eras[j];eras[j]=eras[i];eras[i]=swap;
    }
    for (int i=0;i<n;i++) {
        TerritoryFaction *f=w->factions+first+i;
        f->era=eras[i];
        f->history_kind=eras[i]==QLCG_CIV_PRIMITIVE?QLCG_HISTORY_NONE:
                        eras[i]==QLCG_CIV_EARLY?QLCG_HISTORY_MYTH:QLCG_HISTORY_WRITTEN;
    }
}
