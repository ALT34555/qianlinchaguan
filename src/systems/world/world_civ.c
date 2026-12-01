/* planet_civ */
#include "world_town.h"
#include "planet_macro.h"
#include "world_internal.h"
#include "world_civ_placement.h"
#include "world_civ_habitat.h"
#include "world_polity.h"
#include "world_claims.h"
#include "world_lot.h"
#include "model/buildings/editor_buildings.h"
#include "world_settlement.h"
#include "surface_foundation.h"
#include "world_culture.h"
#include "faction_naming.h"
#include "../../core/math_util.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <limits.h>

enum { FLAG_SURVEY_RADIUS=2, FLAG_SAMPLE_STEP=CHUNK_SIZE/2, FLAG_CACHE_SIDE=16 };

typedef struct {
    int x,z;
    float height;
    bool valid;
} FlagHeight;

typedef struct {
    FlagHeight points[FLAG_CACHE_SIDE][FLAG_CACHE_SIDE];
} FlagSurvey;

static float flag_height(const MacroWorld *w,FlagSurvey *survey,int x,int z,int period) {
    if (period) x=wrap_col(x+period/2,period)-period/2;
    FlagHeight *p=&survey->points[(unsigned)z%FLAG_CACHE_SIDE][(unsigned)x%FLAG_CACHE_SIDE];
    if (!p->valid || p->x!=x || p->z!=z) {
        float h=qlcg_surface_before_foundations(w,(float)x*FLAG_SAMPLE_STEP,(float)z*FLAG_SAMPLE_STEP);
        *p=(FlagHeight){.x=x,.z=z,.height=h,.valid=true};
    }
    return p->height;
}

static bool gentle_triangle(float corner,float along_x,float along_z) {
    const float max_rise=FLAG_SAMPLE_STEP/3.f;
    float dx=along_x-corner,dz=along_z-corner;
    return dx*dx+dz*dz<=max_rise*max_rise;
}

static bool survey_flag_site(const MacroWorld *w,int cx,int cz,FlagSurvey *survey) {
    if (!w || !qlcg_claims_canonical(w,&cx,cz)) return false;
    int west=cx-FLAG_SURVEY_RADIUS,east=cx+FLAG_SURVEY_RADIUS;
    if (!qlcg_claims_canonical(w,&west,cz-FLAG_SURVEY_RADIUS) ||
        !qlcg_claims_canonical(w,&east,cz+FLAG_SURVEY_RADIUS)) return false;
    if (!w->height) return qlcg_claims_land(w,cx,cz);
    int period=qlcg_world_flat(w)?0:(int)lroundf(w->circumference/FLAG_SAMPLE_STEP);
    int x0=2*(cx-FLAG_SURVEY_RADIUS),x1=2*(cx+FLAG_SURVEY_RADIUS+1);
    int z0=2*(cz-FLAG_SURVEY_RADIUS),z1=2*(cz+FLAG_SURVEY_RADIUS+1);
    for (int z=z0;z<z1;z++) {
        float north=flag_height(w,survey,x0,z,period),south=flag_height(w,survey,x0,z+1,period);
        for (int x=x0+1;x<=x1;x++) {
            float next_north=flag_height(w,survey,x,z,period),next_south=flag_height(w,survey,x,z+1,period);
            if (!gentle_triangle(north,next_north,south) || !gentle_triangle(next_south,south,next_north)) return false;
            north=next_north;south=next_south;
        }
    }
    return true;
}

bool qlcg_natural_flag_terrain(const MacroWorld *w,int cx,int cz) {
    FlagSurvey survey={0};
    return survey_flag_site(w,cx,cz,&survey);
}

bool qlcg_civ_claim_initial(MacroWorld *w,TerritoryFaction *f,const char *salt,const char *name) {
    qlcg_faction_init_identity(f,w->opt.seed,salt,name);
    if (!qlcg_claims_seed(w,f)) return false;
    f->occupations[DOLL_ROLE_PROCESS]=0;
    f->occupations[DOLL_JOB_FORAGER]=1;
    return true;
}

static bool seed_initial_flag(MacroWorld *w,TerritoryFaction *f,const char *salt,const char *name) {
    int cx=f->cx,cz=f->cz;
    FlagSurvey survey={0};
    for (int radius=0;radius<=8;radius++) {
        for (int z=-radius;z<=radius;z++) for (int x=-radius;x<=radius;x++) {
            if (abs(x)!=radius && abs(z)!=radius) continue;
            f->cx=cx+x;f->cz=cz+z;
            if (!qlcg_claims_canonical(w,&f->cx,f->cz)) continue;
            f->wx=(f->cx+.5f)*CHUNK_SIZE;f->wz=(f->cz+.5f)*CHUNK_SIZE;
            f->flag_cell=qlcg_world_cell_at_wxz(w,f->wx,f->wz);
            if (w->water[f->flag_cell] || w->claim_faction[f->flag_cell]>=0) continue;
            if (!f->is_player && !survey_flag_site(w,f->cx,f->cz,&survey)) continue;
            if (qlcg_civ_claim_initial(w,f,salt,name)) return true;
        }
    }
    return false;
}

/* 从外围八块中无放回抽取营地。 */
void qlcg_world_seed_flag_settlement(MacroWorld *w,const TerritoryFaction *f,bool settle_free) {
    if(!w || !f) return;
    const QlcgLot *center=qlcg_lot_local(w,f->cx,f->cz);
    if((center && center->flag_phase) || !qlcg_flag_site_seed(w,f)) return;
    static const int offsets[8][2]={{-1,-1},{0,-1},{1,-1},{-1,0},{1,0},{-1,1},{0,1},{1,1}};
    int order[8]={0,1,2,3,4,5,6,7};
    uint32_t seed=qlcg_hash_u32(w->opt.seed^qlcg_hash_str(f->uid));
    int camp_count=qlcg_camp_pack_count();
    int travel_styles[]={qlcg_lot_style_find("house_0006"),qlcg_lot_style_find("house_0007")};
    int remaining=2+(int)(seed%3);
    int farms[2][2];
    float yaw=qlcg_settlement_yaw(f);
    for(int k=0;k<2;k++) qlcg_civ_farm_offset(yaw,k,&farms[k][0],&farms[k][1]);
    for(int i=0;i<8 && remaining;i++) {
        seed=qlcg_hash_u32(seed+1);
        int j=i+(int)(seed%(8-i)),direction=order[j];
        order[j]=order[i];
        int dx=offsets[direction][0],dz=offsets[direction][1];
        bool farmland=false;
        for(int k=0;k<2;k++) if(dx==farms[k][0] && dz==farms[k][1]) farmland=true;
        if(farmland) continue;
        int cx=f->cx+dx,cz=f->cz+dz;
        const QlcgChunkClaim *claim=qlcg_claims_at(w,cx,cz);
        if(qlcg_lot_scene_at(w,cx,cz)) continue;
        if(claim && (claim->faction!=f->id || claim->type!=QLCG_TERRITORY_CHUNK)) continue;
        if(!claim && (!settle_free || !qlcg_claims_land(w,cx,cz))) continue;
        QlcgLotEntry *entry=calloc(1,sizeof(*entry));
        if(!entry) return;
        entry->faction=f->id;
        unsigned choice=(seed>>8)%(unsigned)(camp_count+2);
        int style=choice<(unsigned)camp_count?(int)choice:travel_styles[choice-camp_count];
        if(qlcg_lot_preset(&entry->lot,style,seed,(seed>>24)&3) &&
           (claim || qlcg_claims_add(w,cx,cz,f->id,QLCG_TERRITORY_CHUNK))) {
            if(qlcg_lot_swap_entry(w,cx,cz,&entry)) remaining--;
            else if(!claim) qlcg_claims_release(w,cx,cz,f->id);
        }
        if(entry) {free(entry->lot.parts);free(entry);}
    }
}

/* 固定数量世界的随机落旗 */
static void seed_fixed_count_flags(MacroWorld *w) {
    int N=w->cell_count;
    uint32_t rng = w->opt.seed ^ 0xA5A55A5Au;
    int target_civs = qlcg_clampi(w->opt.initial_civ_limit, 0, 48);
    int spawned_civs = 0;
    for (int attempt = 0; attempt < target_civs * 24 && spawned_civs < target_civs && w->faction_count < MAX_FACTIONS; ++attempt) {
        int cell = (int)(qlcg_rand01(&rng) * (float)N) % N;
        if (w->water[cell] || w->claim_faction[cell] >= 0) continue;
        if (w->height[cell] < 8.0f || w->height[cell] > 420.0f) continue;
        if (w->moisture[cell] < 0.22f || w->temperature[cell] < -4.0f) continue;

        float wx, wz;
        qlcg_world_cell_center(w, cell, &wx, &wz);
        bool too_close = false;
        for (int f = 0; f < w->faction_count; ++f) {
            float dx = fabsf(wx - w->factions[f].wx);
            if (!qlcg_world_flat(w) && dx > w->circumference * 0.5f) dx = w->circumference - dx;
            float dz = wz - w->factions[f].wz;
            if (hypotf(dx, dz) < w->circumference * 0.045f) { too_close = true; break; }
        }
        if (too_close) continue;

        int fid = w->faction_count;
        TerritoryFaction *tf = &w->factions[fid];
        tf->active = true;
        tf->id = fid;
        tf->is_player = false;
        tf->flag_cell  = cell;
        tf->cx = (int)floorf(wx / (float)CHUNK_SIZE);
        tf->cz = (int)floorf(wz / (float)CHUNK_SIZE);
        tf->wx = (tf->cx+.5f)*CHUNK_SIZE;
        tf->wz = (tf->cz+.5f)*CHUNK_SIZE;
        tf->level=0;
        if(!seed_initial_flag(w,tf,"initial",NULL)) continue;
        cell=tf->flag_cell;
        w->claim_faction[cell]=(int16_t)fid;
        w->claim_type[cell]=2;
        w->faction_count++;
        spawned_civs++;
    }
}

static bool grow_initial_claims(MacroWorld *w) {
    if (w->opt.initial_civ_limit>QLCG_CIV_USE_SITE_AREA || w->opt.civ_degree<2) return true;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active) continue;
        int tier=f->is_player?qlcg_civ_tier(qlcg_civ_region(w,f->flag_cell).score):w->civ_sites[i].tier;
        int goal=12+(w->opt.civ_degree-1)+3*(f->era-1)+2*(2-tier);
        int count=qlcg_claims_count(w,i);
        while (count<goal) {
            int x,z;
            if (!qlcg_claims_candidate(w,i,&x,&z)) break;
            if (!qlcg_claims_add(w,x,z,i,QLCG_TERRITORY_CHUNK)) return false;
            count++;
        }
    }
    return true;
}

static bool build_civilizations(MacroWorld *w, bool seed_settlements) {
    w->last_civ_day = INT_MIN;
    int N = w->cell_count;
    for (int i = 0; i < N; ++i) {
        w->claim_faction[i] = -1;
        w->claim_type[i] = 0;
    }
    w->faction_count = 0;
    w->cultures.count = 0;

    /* 选出高分宜居出生点 */
    float best_sc = -1e9f;
    bool home=qlcg_world_flat(w) && !w->opt.plane_x && !w->opt.plane_z;
    bool has_player_spawn=!qlcg_world_flat(w) || home;
    bool density=w->opt.initial_civ_limit==QLCG_CIV_USE_DENSITY;
    bool habitat=w->opt.initial_civ_limit<=QLCG_CIV_LEGACY_HABITAT;
    QlcgCivRegions local={0};
    QlcgCivRegions *index=w->creator_regions?w->creator_regions:&local;
    bool cached=index->regions!=NULL;
    if (habitat && !cached && (w->opt.artificial_enabled || w->creator_regions)) {
        index->regions=calloc((size_t)N,sizeof(*index->regions));
        if (!index->regions) return false;
    }
    if (density) w->civ_generation=qlcg_civ_budget(w,has_player_spawn);
    int budget=w->civ_generation.budget;
    int candidate_count=0;
    QlcgCivCandidate *candidates=NULL;
    if (budget && w->generated_land_cells>0) {
        candidates=malloc((size_t)w->generated_land_cells*sizeof(*candidates));
        if (!candidates) {qlcg_civ_regions_free(&local);return false;}
    }
    int best_spawn=w->columns*(w->rows/2)+w->columns/2;
    int fallback=-1;
    for (int i=0;!cached && i<N;i++) {
        float sc;
        if (habitat) {
            QlcgCivRegion region=qlcg_civ_region(w,i);
            if (!region.weight) continue;
            if (index->regions) {
                if (!qlcg_civ_index_region(index,i,region)) {
                    qlcg_civ_regions_free(&local);
                    return false;
                }
            } else index->counts[region.weight/2]++;
            sc=region.score;
        } else {
            if (w->water[i]!=0 && w->water[i]!=3) continue;
            sc=qlcg_civ_habitability(w,i);
            if (candidates) candidates[candidate_count++]=qlcg_civ_candidate(w,i,sc);
        }
        if (w->water[i]) continue;
        float h = w->height[i];
        float t = w->temperature[i];
        if(home) {
            if(t<8 || t>=24) continue;
            if(fallback<0 || h<w->height[fallback]) fallback=i;
        }
        if (h < 12.0f || h > 360.0f) continue;
        if (sc > best_sc) { best_sc = sc; best_spawn = i; }
    }
    if(best_sc==-1e9f && fallback>=0) best_spawn=fallback;
    if (cached) best_spawn=index->best_spawn; else index->best_spawn=best_spawn;
    float spawn_x,spawn_z;
    qlcg_world_cell_center(w,best_spawn,&spawn_x,&spawn_z);
    w->civ_spawn_cx=(int)floorf(spawn_x/CHUNK_SIZE);
    w->civ_spawn_cz=(int)floorf(spawn_z/CHUNK_SIZE);
    w->spawn_cell=has_player_spawn?best_spawn:-1;
    w->spawn_wx=w->spawn_wz=0;w->spawn_cx=w->spawn_cz=0;
    if(has_player_spawn) {
        qlcg_world_cell_center(w, best_spawn, &w->spawn_wx, &w->spawn_wz);
        w->spawn_cx = (int)floorf(w->spawn_wx / (float)CHUNK_SIZE);
        w->spawn_cz = (int)floorf(w->spawn_wz / (float)CHUNK_SIZE);
    }

    if (habitat) qlcg_civ_region_budget(w,index->counts,has_player_spawn);
    budget=w->civ_generation.budget;
    bool reserved=qlcg_claims_reserve(w,budget?(size_t)(budget+1)*12:0);
    if (!reserved || !w->opt.artificial_enabled) {
        qlcg_civ_regions_free(&local);
        free(candidates);
        return reserved;
    }

    /* 1. 己方置旗地（9001） */
    if ((w->opt.initial_doll || w->opt.play_mode==PLAY_MODE_SURVIVAL) && w->opt.spawn_as_flag && (!qlcg_world_flat(w) || (!w->opt.plane_x && !w->opt.plane_z)) && w->faction_count < MAX_FACTIONS) {
        TerritoryFaction *tf = &w->factions[w->faction_count];
        tf->active = true;
        tf->id = 0;
        tf->is_player = true;
        tf->main_color = w->opt.faction_main_color;
        tf->trim_color = w->opt.faction_trim_color;
        tf->flag_cell  = best_spawn;
        tf->cx = w->spawn_cx;
        tf->cz = w->spawn_cz;
        tf->level=0;
        bool seeded=seed_initial_flag(w,tf,"ren",w->opt.ren_ming);
        for (int cell=0;!seeded && cell<N;cell++) {
            if (cell==best_spawn || w->water[cell]) continue;
            qlcg_world_cell_center(w,cell,&tf->wx,&tf->wz);
            tf->cx=(int)floorf(tf->wx/CHUNK_SIZE);tf->cz=(int)floorf(tf->wz/CHUNK_SIZE);
            seeded=seed_initial_flag(w,tf,"ren",w->opt.ren_ming);
        }
        if(seeded) {
            w->spawn_cell=tf->flag_cell;
            w->civ_spawn_cx=w->spawn_cx=tf->cx;
            w->civ_spawn_cz=w->spawn_cz=tf->cz;
            if (tf->flag_cell!=best_spawn || (int)floorf(w->spawn_wx/CHUNK_SIZE)!=tf->cx ||
                (int)floorf(w->spawn_wz/CHUNK_SIZE)!=tf->cz) {
                w->spawn_wx=tf->wx;w->spawn_wz=tf->wz;
            }
            w->claim_faction[tf->flag_cell]=0;
            w->claim_type[tf->flag_cell]=2;
            w->faction_count++;
        }
    }

    if (habitat) qlcg_civ_place_groups(w,index);
    else if (density) qlcg_civ_place_candidates(w,candidates,candidate_count);
    else seed_fixed_count_flags(w);
    free(candidates);

    bool ok=!habitat || qlcg_polity_generate(w,w->opt.polity_depth_max);
    if (!habitat) qlcg_polity_summary(w);
    if (w->opt.civ_degree==9 && (w->civ_generation.placed!=w->civ_generation.budget ||
        (!w->faction_count && w->generated_land_cells))) ok=false;
    ok=ok && grow_initial_claims(w) && qlcg_polity_jurisdictions_with_regions(w,index);
    if (ok && seed_settlements && w->opt.initial_civ_limit==QLCG_CIV_CONTINUOUS) ok=qlcg_seed_towns(w,index);
    qlcg_civ_regions_free(&local);
    if (!ok) return false;
    if (seed_settlements && w->opt.initial_civ_limit!=QLCG_CIV_CONTINUOUS) {
        w->seeding_lots=true;
        for(int i=0;i<w->faction_count;i++) qlcg_world_seed_flag_settlement(w,&w->factions[i],false);
        qlcg_lot_finish_seeding(w);
    }
    qlcg_world_seed_cultures(w);
    qlcg_faction_seed_leader_names(w);
    return true;
}

bool build_initial_civilizations(MacroWorld *w) {
    return build_civilizations(w,true);
}

bool build_initial_civilizations_for_load(MacroWorld *w) {
    return build_civilizations(w,false);
}

/* 重建舆图底色、模拟卫星图、坡度阴影与主河矢量 */
