/* 初始旗地预算、候选位置与档位配额 */
#include "world_civ_placement.h"
#include "world_claims.h"
#include "surface_internal.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

QlcgCivGeneration qlcg_civ_budget(const MacroWorld *w,bool home) {
    static const int density[QLCG_CIV_ERA_UNLOCKED+1]={
        [QLCG_CIV_PRIMITIVE]=4, [QLCG_CIV_EARLY]=6, [QLCG_CIV_ANCIENT]=8
    };
    uint64_t side=(uint64_t)w->opt.chunks_per_cell;
    QlcgCivGeneration gen={.land_chunks=(uint64_t)w->generated_land_cells*side*side};
    int era=w->opt.civ_era;
    if (era<=QLCG_CIV_NONE || era>QLCG_CIV_ERA_UNLOCKED) return gen;
    gen.required_roots=home?QLCG_CIV_MIN_ROOTS:0;
    gen.raw_target=(gen.land_chunks*density[era]+5000)/10000;
    gen.budget=gen.raw_target>112?112:(int)gen.raw_target;
    if (gen.budget<gen.required_roots) gen.budget=gen.required_roots;
    return gen;
}

float qlcg_civ_habitability(const MacroWorld *w,int cell) {
    return 100.f-fabsf(w->temperature[cell]-20.f)*2.4f-fabsf(w->moisture[cell]-.62f)*45.f+
           (w->river_width[cell]>6.f?28.f:0.f);
}

QlcgCivCandidate qlcg_civ_candidate(const MacroWorld *w,int cell,float habitability) {
    uint32_t rng=qlcg_hash_u32(w->opt.seed^(uint32_t)cell);
    float highland=fmaxf(0.f,w->height[cell]-360.f)/40.f;
    return (QlcgCivCandidate){cell,habitability-highland+24.f*qlcg_rand01(&rng)};
}

static int compare_cells(const void *left,const void *right) {
    const QlcgCivCandidate *a=left,*b=right;
    if (a->score>b->score) return -1;
    if (a->score<b->score) return 1;
    return a->cell-b->cell;
}

static bool too_near(const MacroWorld *w,int cx,int cz,int gap) {
    if (!gap) return false;
    for (int i=0;i<w->faction_count;i++) {
        int dx=abs(cx-w->factions[i].cx),dz=abs(cz-w->factions[i].cz);
        if (!qlcg_world_flat(w) && dx>w->equator_chunks/2) dx=w->equator_chunks-dx;
        if ((int64_t)dx*dx+(int64_t)dz*dz<(int64_t)gap*gap) return true;
    }
    return false;
}

bool qlcg_civ_try_site(MacroWorld *w,int cell,int cx,int cz,int gap) {
    QlcgCivGeneration *gen=&w->civ_generation;
    if (w->faction_count>=MAX_FACTIONS) return false;
    if (too_near(w,cx,cz,gap)) {gen->rejected_spacing++;return false;}
    if (!qlcg_claims_land(w,cx,cz)) {gen->rejected_water++;return false;}
    if (w->opt.initial_civ_limit<=QLCG_CIV_LEGACY_HABITAT) {
        SurfaceMapPoint at;
        qlcg_sample_surface_detail_map(w,(cx+.5)*CHUNK_SIZE,(cz+.5)*CHUNK_SIZE,&at);
        if (!isfinite(at.h) || at.h<=at.wl+.02f) {gen->rejected_water++;return false;}
    }
    if (qlcg_claims_at(w,cx,cz)) {gen->rejected_claims++;return false;}
    if (!qlcg_natural_flag_terrain(w,cx,cz)) {gen->rejected_slope++;return false;}
    int id=w->faction_count;
    TerritoryFaction flag={.active=true,.id=id,.flag_cell=cell,.cx=cx,.cz=cz,
                           .wx=(cx+.5f)*CHUNK_SIZE,.wz=(cz+.5f)*CHUNK_SIZE};
    if (!qlcg_civ_claim_initial(w,&flag,"initial",NULL)) {gen->rejected_claims++;return false;}
    w->factions[id]=flag;
    w->faction_count++;
    gen->placed++;
    qlcg_claims_refresh_flag_cell(w,cell);
    return true;
}

static void place_until(MacroWorld *w,const QlcgCivCandidate *cells,int count,
                        int goal,int initial_gap,uint32_t *rng) {
    int side=w->opt.chunks_per_cell;
    for (int pass=0;pass<3 && w->civ_generation.placed<goal;pass++) {
        int tries=32+goal*(8<<pass);
        int span=pass==0?count/5:pass==1?count/2:count;
        if (span<tries) span=tries;
        if (span>count) span=count;
        int gap=pass==0?initial_gap:pass==1?initial_gap/4:0;
        for (int i=0;i<tries && w->civ_generation.placed<goal;i++) {
            int pick=i%span;
            if (span>tries) {
                int lo=(int)((int64_t)i*span/tries),hi=(int)((int64_t)(i+1)*span/tries);
                pick=lo+(int)(qlcg_hash_u32(++*rng)%(unsigned)(hi-lo));
            }
            int cell=cells[pick].cell;
            int x=(cell%w->columns-w->columns/2)*side+(int)(qlcg_hash_u32(++*rng)%(unsigned)side);
            int z=(cell/w->columns-w->rows/2)*side+(int)(qlcg_hash_u32(++*rng)%(unsigned)side);
            qlcg_civ_try_site(w,cell,x,z,gap);
        }
    }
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

void qlcg_civ_place_candidates(MacroWorld *w,QlcgCivCandidate *cells,int count) {
    int goal=w->civ_generation.budget,first=w->faction_count;
    if (!goal || !count) return;
    qsort(cells,(size_t)count,sizeof(*cells),compare_cells);
    uint32_t rng=w->opt.seed^0x666c6167u;
    int roots=goal<QLCG_CIV_MIN_ROOTS?goal:QLCG_CIV_MIN_ROOTS;
    place_until(w,cells,count,roots,w->equator_chunks/8,&rng);
    int gap=(int)(.5*sqrt((double)w->civ_generation.land_chunks/goal));
    place_until(w,cells,count,goal,gap,&rng);
    qlcg_civ_assign_eras(w,first);
}
