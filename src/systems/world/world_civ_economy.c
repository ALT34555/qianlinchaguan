#include "world_town.h"
#include "world_lot.h"
#include "world_civ_internal.h"
#include "cave_deposits.h"
#include "cave_ore.h"
#include "world_governance_internal.h"
#include "world_claims.h"
#include "world_culture.h"
#include "world_settlement.h"
#include "world_farm_surface.h"
#include "../dolls/doll_life.h"
#include "world_infinite.h"
#include "climate_season.h"
#include "model/plant_def.h"
#include "../calendar/calendar.h"
#include "../calendar/jd_astronomy.h"
#include "../civilization/civ_content.h"
#include "core/binary.h"
#include "core/math_util.h"
#include "core/i18n.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void farm_changed(MacroWorld *w) {
    w->civ_economy->farm_revision++;
}
void qlcg_civ_economy_invalidate_farms(MacroWorld *w,bool land) {
    (void)land;
    if (w && w->civ_economy) farm_changed(w);
}

void qlcg_civ_economy_free(MacroWorld *w) {
    if (!w || !w->civ_economy) return;
    for (int i=0;i<MAX_FACTIONS;i++) {
        free(w->civ_economy->factions[i].stock);
        free(w->civ_economy->factions[i].warehouse);
    }
    free(w->civ_economy);w->civ_economy=NULL;
}

bool qlcg_civ_has_community_center(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !qlcg_faction_has_territory(f) || !w->opt.artificial_enabled ||
        f->flag_cell<0 || f->flag_cell>=w->cell_count) return false;
    if (w->chunk_claims) {
        const QlcgChunkClaim *claim=qlcg_claims_at(w,f->cx,f->cz);
        return claim && claim->faction==f->id && claim->type==QLCG_CENTER_CHUNK;
    }
    int cell=f->flag_cell;
    return w->claim_faction && w->water && w->claim_faction[cell]==f->id && !w->water[cell] &&
        (!w->claim_type || w->claim_type[cell]==2);
}
static bool valid_flag(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_civ_has_community_center(w,f);
}
static int building_demand(const MacroWorld *w,const TerritoryFaction *f) {
    struct CivEconomy *economy=w->civ_economy;
    if (!economy->buildings_cached || economy->building_revision!=w->territory_revision) {
        memset(economy->building_energy,0,sizeof(economy->building_energy));
        for (const QlcgLotEntry *e=w->lots;e;e=e->next) {
            if ((unsigned)e->faction>=MAX_FACTIONS || e->lot.offset_x || e->lot.offset_z) continue;
            economy->building_energy[e->faction]+=qlcg_lot_daily_energy(w,e->cx,e->cz,&e->lot);
        }
        economy->building_revision=w->territory_revision;
        economy->buildings_cached=true;
    }
    int implicit_camp=valid_flag(w,f) && !qlcg_lot_local(w,f->cx,f->cz);
    return implicit_camp+economy->building_energy[f->id];
}
float qlcg_civ_labor_efficiency(const MacroWorld *w,const TerritoryFaction *f) {
    if (!valid_flag(w,f)) return 0;
    int cell=f->flag_cell;
    float moisture=w->moisture?w->moisture[cell]:.5f;
    float forest=w->forest_bonus?w->forest_bonus[cell]:.5f;
    if (!isfinite(moisture) || !isfinite(forest)) return 0;
    moisture=fmaxf(0,fminf(1,moisture));forest=fmaxf(0,fminf(1,forest));
    return fminf(1.25f,.5f+.75f*moisture+.25f*forest);
}
CivHousehold *qlcg_civ_household_mut(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !f || !f->active || !w->civ_economy || f->id<0 || f->id>=MAX_FACTIONS) return NULL;
    CivHousehold *h=&w->civ_economy->factions[f->id];
    if (!h->initialized || memcmp(h->uid,f->uid,17)) return NULL;
    return h;
}
static CivHousehold *household(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_civ_household_mut(w,f);
}
const QlcgConstructionCrew *qlcg_civ_construction_crew(const MacroWorld *w,const TerritoryFaction *f) {
    CivHousehold *h=household(w,f);
    if (!h || !w->lots || (!f->occupations[DOLL_JOB_CARPENTER] && !f->occupations[DOLL_JOB_MASON])) return NULL;
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    uint32_t carpenters=0,masons=0;
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];
    if (!camp) memcpy(remaining,f->occupations,sizeof(remaining));
    for (int i=0;i<QLCG_CIV_POP_MAX;i++) {
        uint32_t bit=1u<<i;
        int job;
        if (camp) {
            if (!(camp->active_slots&bit) || (qlcg_doll_away(camp)&bit)) continue;
            const QlcgDollLifeResident *r=camp->residents+i;
            if (r->controlled || r->placed || r->combat.unconscious || !qlcg_doll_adult(r) || qlcg_doll_work_blocked(r)) continue;
            job=qlcg_doll_job(r->role);
        } else {
            job=qlcg_doll_next_job(remaining,i);
            if (job<0) break;
            remaining[job]--;
        }
        if (job==DOLL_JOB_CARPENTER) carpenters|=bit;
        if (job==DOLL_JOB_MASON) masons|=bit;
    }
    if (!h->crew_ready || h->crew_land!=w->territory_revision || h->crew_work!=w->construction_revision ||
        h->carpenter_slots!=carpenters || h->mason_slots!=masons) {
        qlcg_lot_assign_crew(w,f,carpenters,masons,&h->crew);
        h->crew_ready=true;h->crew_land=w->territory_revision;h->crew_work=w->construction_revision;
        h->carpenter_slots=carpenters;h->mason_slots=masons;
    }
    return &h->crew;
}
static int farms_count(const CivHousehold *h) {
    int count=0;
    for (int p=0;p<QLCG_CIV_FARMS;p++) count+=h->farms[p].active;
    return count;
}
static bool owned_chunk(const MacroWorld *w,const TerritoryFaction *f,int cx,int cz);
static bool plot_footprint_dry(const MacroWorld *w,int cx,int cz,const QlcgFarmPlot *plot) {
    if (!w->decor_ready) return !w->chunk_claims || qlcg_claims_land(w,cx,cz);
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE;
    float points[QLCG_FARM_FOOTPRINT_POINTS][2];
    qlcg_farm_surface_footprint(plot,points);
    bool cutoff=false;
    for (int k=0;k<QLCG_FARM_FOOTPRINT_POINTS;k++) {
        float ground,water;
        SurfaceWater site;
        qlcg_sample_surface_water(w,x+points[k][0],z+points[k][1],0,&ground,&water,NULL,NULL,NULL,NULL,
            NULL,NULL,k==0?&site:NULL,NULL);
        if (k==0) cutoff=site.form==WATER_FORM_CUTOFF;
        if (!qlcg_farm_surface_dry(ground,cutoff?-1e9f:water)) return false;
    }
    return true;
}
static bool plot_dry(const MacroWorld *w,int cx,int cz,float yaw,const QlcgFarmlandType *type) {
    return type && plot_footprint_dry(w,cx,cz,&(QlcgFarmPlot){.width=type->width,.depth=type->depth,.yaw=yaw});
}
static bool farm_dry(const MacroWorld *w,const TerritoryFaction *f,CivFarm *farm) {
    float yaw=qlcg_settlement_yaw(f);
    if (w->decor_ready && farm->dry_sampled && farm->surface_revision==w->surface_revision &&
        farm->delta_version==w->delta_version && farm->dry_yaw==yaw) return farm->dry;
    farm->dry=plot_dry(w,farm->cx,farm->cz,yaw,qlcg_farmland_type_find(farm->farm_type_id));
    farm->dry_sampled=w->decor_ready;
    farm->surface_revision=w->surface_revision;
    farm->delta_version=w->delta_version;
    farm->dry_yaw=yaw;
    return farm->dry;
}
static bool farm_available(const MacroWorld *w,const TerritoryFaction *f,const CivFarm *farm) {
    return owned_chunk(w,f,farm->cx,farm->cz) && !qlcg_lot_local(w,farm->cx,farm->cz);
}
static const QlcgCropType *farm_crop(const CivFarm *farm) {
    if (!farm->active || !qlcg_farmland_type_find(farm->farm_type_id)) return NULL;
    const QlcgCropType *crop=qlcg_crop_type_find(farm->crop_id);
    return crop && !strcmp(crop->farmland_id,farm->farm_type_id)?crop:NULL;
}
static int crop_cycle_for(const MacroWorld *w,const TerritoryFaction *f) {
    int cell=f->flag_cell;
    if(cell<0 || cell>=w->cell_count) return 365;
    float mean=w->temperature?w->temperature[cell]:15,amp=w->season_amp?w->season_amp[cell]:0;
    if(!isfinite(mean) || !isfinite(amp) || mean<8) return 365;
    amp=fmaxf(0,amp);
    bool perennial=amp<.5f || mean-amp>15 || (mean-amp>=8 && mean+amp<=15);
    return perennial?90:365;
}
static const CivFarm *grain_farm_for(const CivHousehold *h,const QlcgCropType **definition) {
    for (int p=0;p<QLCG_CIV_FARMS;p++) {
        const QlcgCropType *crop=farm_crop(h->farms+p);
        if (crop && crop->annual_food>0) {
            if (definition) *definition=crop;
            return h->farms+p;
        }
    }
    return NULL;
}
static int food_cycle_for(const CivHousehold *h,bool perennial) {
    const QlcgCropType *crop=NULL;grain_farm_for(h,&crop);
    return crop && perennial?crop->continuous_days:365;
}
typedef struct {
    int food,away,foragers,gathered;
    int adults,carpenters,masons,builders,materials,energy,helpers,blocked,blocked_farmers,farmers;
    const QlcgConstructionCrew *crew;
    bool idle_helper,patrol;
} DailyResources;

static DailyResources daily_resources(const MacroWorld *w,const TerritoryFaction *f,int day) {
    DailyResources result={0};
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    int watch=qlcg_governance_patrol_slot(w,f);
    result.patrol=watch>=0;
    if (!camp) {
        result.adults=qlcg_civ_npc_count(w,f)-f->additional_residents;
        result.food=3*result.adults;
        result.carpenters=f->occupations[DOLL_JOB_CARPENTER];
        result.masons=f->occupations[DOLL_JOB_MASON];
        result.helpers=result.adults-result.carpenters-result.masons;
        result.foragers=f->occupations[DOLL_JOB_FORAGER];
        result.farmers=f->occupations[DOLL_ROLE_GATHER];
        result.idle_helper=f->occupations[DOLL_ROLE_PROCESS]!=0;
        if (watch>=0 && result.helpers>0) result.helpers--;
    } else for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        bool adult=qlcg_doll_adult(r);
        if (adult) result.adults++;
        if (r->controlled) continue;
        int points=r->gestation_minutes?4:adult?3:r->age_days<6*QLCG_DOLL_YEAR_DAYS?1:2;
        if (qlcg_doll_away(camp)&(1u<<i)) {result.away+=points;continue;}
        result.food+=points;
        bool unfit=qlcg_doll_work_blocked(r) || r->combat.unconscious;
        if (!r->placed && !unfit && i!=watch && r->role!=DOLL_ROLE_CARPENTER && r->role!=DOLL_ROLE_MASON) {
            result.helpers++;
            if (adult && r->role==DOLL_ROLE_PROCESS) result.idle_helper=true;
        }
        if (adult && !r->placed) {
            if (unfit) {
                result.blocked++;
                if (r->role==DOLL_ROLE_GATHER) result.blocked_farmers++;
                continue;
            }
            if (r->role==DOLL_ROLE_GATHER) result.farmers++;
            if (r->role==DOLL_ROLE_FORAGER) result.foragers++;
            if (r->role==DOLL_ROLE_CARPENTER) result.carpenters++;
            if (r->role==DOLL_ROLE_MASON) result.masons++;
        }
    }
    for (unsigned i=0;camp && i<camp->bucket_count;i++) {
        const QlcgDollPopulationBucket *b=camp->buckets+i;
        bool adult=b->age>=4;
        result.food+=b->count*(b->pregnant?4:adult?3:b->age<3?1:2);
        if (!adult) continue;
        result.adults+=b->count;
        result.farmers+=b->count*(b->job==qlcg_doll_job(DOLL_ROLE_GATHER));
        result.foragers+=b->count*(b->job==DOLL_JOB_FORAGER);
        result.carpenters+=b->count*(b->job==DOLL_JOB_CARPENTER);
        result.masons+=b->count*(b->job==DOLL_JOB_MASON);
        result.helpers+=b->count*(b->job!=DOLL_JOB_CARPENTER && b->job!=DOLL_JOB_MASON);
    }
    for (int i=0;i<f->additional_residents;i++) {
        int job=f->residents[i].job;
        result.adults++;result.food+=3;
        result.farmers+=job==qlcg_doll_job(DOLL_ROLE_GATHER);
        result.foragers+=job==DOLL_JOB_FORAGER;result.carpenters+=job==DOLL_JOB_CARPENTER;
        result.masons+=job==DOLL_JOB_MASON;result.helpers+=job!=DOLL_JOB_CARPENTER && job!=DOLL_JOB_MASON;
    }
    if (result.idle_helper && result.helpers>0 &&
        (qlcg_faction_policy_effective(w,f)&QLCG_FACTION_POLICY_FARM)) {
        const CivHousehold *home=household(w,f);
        if (home && grain_farm_for(home,NULL)) result.farmers++;
        else result.foragers++;
        result.helpers--;
    }
    result.crew=qlcg_civ_construction_crew(w,f);
    if (result.crew) {
        result.carpenters-=result.crew->carpenters;result.masons-=result.crew->masons;
        result.builders=result.crew->carpenters+result.crew->masons;
    }
    if (result.foragers || result.carpenters || result.masons) {
        uint32_t seed=qlcg_hash_str(f->uid)^qlcg_hash_u32((uint32_t)day);
        for (int i=0;i<result.foragers;i++) result.gathered+=3+(int)(qlcg_hash_u32(seed+(uint32_t)i)%4);
        for (int i=0;i<result.masons;i++) result.materials+=1+(int)(qlcg_hash_u32((seed^0x728f19abu)+(uint32_t)i)%3);
        for (int i=0;i<result.carpenters;i++) {
            uint32_t draw=qlcg_hash_u32((seed^0xb0e15a3du)+(uint32_t)i);
            if (draw&1u) result.materials+=1+(int)((draw>>1)%3);
            else result.energy+=3+(int)((draw>>1)%5);
        }
    }
    return result;
}
static int capacity_for(const MacroWorld *w,const TerritoryFaction *f,CivHousehold *h,
                        bool flag_valid,const bool *farm_owned,int foragers) {
    if (!flag_valid) return 1;
    int cell=f->flag_cell;
    float mean=w->temperature?w->temperature[cell]:15,amp=w->season_amp?w->season_amp[cell]:0;
    float wet=w->moisture?w->moisture[cell]:.5f;
    if (!isfinite(mean) || !isfinite(amp) || !isfinite(wet)) return 1;
    int annual_food=foragers*365*9/2;bool perennial=crop_cycle_for(w,f)==90;
    for(int p=0;p<QLCG_CIV_FARMS;p++) {
        const QlcgCropType *crop=farm_crop(h->farms+p);
        if (crop && mean+amp>=crop->temperature.min && mean-amp<=crop->temperature.max &&
            wet>=crop->moisture.min && wet<=crop->moisture.max &&
            (perennial || crop->maturity_days<=365) &&
            (farm_owned?farm_owned[p]:(farm_available(w,f,h->farms+p) && farm_dry(w,f,h->farms+p))))
            annual_food+=crop->annual_food;
    }
    int capacity=annual_food*85/100/(365*3);
    return capacity<1?1:capacity>QLCG_TOWN_RESIDENTS?QLCG_TOWN_RESIDENTS:capacity;
}
static int food_reserve_for(const MacroWorld *w,const TerritoryFaction *f,const CivHousehold *h,DailyResources rations) {
    int remaining=h->cycle_days-h->work_days;
    const CivFarm *grain=grain_farm_for(h,NULL);
    if (!grain) remaining=0;
    else if(h->harvests) {
        int64_t elapsed=(int64_t)h->last_day-grain->last_harvest;
        if (elapsed<=h->work_days) remaining=elapsed<h->cycle_days?h->cycle_days-(int)elapsed:30;
    }
    if(remaining<30)remaining=30;
    int daily=rations.food-rations.foragers*3;
    return qlcg_gov_reserve_food(w,f,(daily>0?daily:0)*remaining+rations.food*7,rations.food);
}
int qlcg_civ_food_reserve(const MacroWorld *w,const TerritoryFaction *f,const CivHousehold *h) {
    return food_reserve_for(w,f,h,daily_resources(w,f,h->last_day));
}
static void add_resource(int *value,int64_t amount) {
    int64_t total=(int64_t)*value+amount;
    *value=total>QLCG_CIV_RESOURCE_MAX?QLCG_CIV_RESOURCE_MAX:total<0?0:(int)total;
}
bool qlcg_civ_economy_ration(const MacroWorld *w,const TerritoryFaction *f,int utc_day) {
    const CivHousehold *h=household(w,f);
    return h && w->opt.artificial_enabled && f->active && h->last_day>=utc_day && !h->starvation;
}
bool qlcg_civ_economy_credit_harvest(MacroWorld *w,const TerritoryFaction *f,int food,int wood,int fiber) {
    CivHousehold *h=household(w,f);
    if (!h || !w->opt.artificial_enabled || !f->active || food<0 || wood<0 || fiber<0) return false;
    add_resource(&h->food,food);add_resource(&h->materials,(int64_t)wood+fiber);
    w->civ_economy->revision++;
    return true;
}
static bool owned_chunk(const MacroWorld *w,const TerritoryFaction *f,int cx,int cz) {
    if(w->chunk_claims) {
        return qlcg_district_owner(w,cx,cz)==f->id;
    }
    if (w->columns<=0 || w->rows<=0 || w->circumference<=0) return false;
    float x=((float)cx+.5f)*CHUNK_SIZE,z=((float)cz+.5f)*CHUNK_SIZE;
    if (qlcg_world_flat(w)) {
        double lx,lz;
        if (qlcg_infinite_resolve(w,x,z,&lx,&lz)!=w) return false;
    } else if (fabsf(z)>w->circumference*.25f) return false;
    int cell=qlcg_world_cell_at_wxz(w,x,z);
    return cell>=0 && cell<w->cell_count && w->claim_faction[cell]==f->id && !w->water[cell];
}
void qlcg_civ_farm_offset(float yaw,int slot,int *dx,int *dz) {
    int c=(int)lroundf(cosf(yaw)),s=(int)lroundf(sinf(yaw));
    *dx=slot?-s:c;*dz=slot?c:s;
}
static float range_gap(float value,QlcgCivRange range) {
    return fmaxf(0,fmaxf(range.min-value,value-range.max));
}
const QlcgCropType *qlcg_town_food_crop(const MacroWorld *w,int cell) {
    const QlcgCropType *best=qlcg_crop_type_select(w,cell,"food");
    if (best) return best;
    float gap=INFINITY;
    for (int i=0;i<qlcg_crop_type_count();i++) {
        const QlcgCropType *crop=qlcg_crop_type_at(i);
        if (!crop->selectable || strcmp(crop->role,"food") || crop->annual_food<=0) continue;
        float distance=range_gap(w->temperature[cell],crop->mean_temp)+
            40*range_gap(w->moisture[cell],crop->moisture)+range_gap(w->season_amp[cell],crop->amplitude);
        if (distance<gap || (distance==gap && best && crop->annual_food>best->annual_food)) {gap=distance;best=crop;}
    }
    return best;
}
static bool plant_farm(MacroWorld *w,const TerritoryFaction *f,CivHousehold *h,int slot,int day,
                       int cx,int cz,bool grain,bool charge,
                       const QlcgCropType *crop,const QlcgFarmlandType *type) {
    if (!h || (unsigned)slot>=QLCG_CIV_FARMS || !qlcg_claims_canonical(w,&cx,cz)) return false;
    CivFarm *farm=h->farms+slot;
    if (farm->active || (charge && (h->food<3 || h->materials<8)) ||
        !owned_chunk(w,f,cx,cz) || qlcg_lot_local(w,cx,cz)) return false;
    if (charge || farm->crop_id[0]) {
        crop=farm->crop_id[0]?qlcg_crop_type_find(farm->crop_id):
            qlcg_crop_type_select(w,f->flag_cell,grain?"food":"fiber");
        type=crop?qlcg_farmland_type_find(crop->farmland_id):NULL;
    }
    if (!type) return false;
    for (int i=0;i<QLCG_CIV_FARMS;i++) if (h->farms[i].active && h->farms[i].cx==cx && h->farms[i].cz==cz) return false;
    float yaw=qlcg_settlement_yaw(f);
    if (!plot_dry(w,cx,cz,yaw,type)) return false;
    *farm=(CivFarm){.active=1,.cx=cx,.cz=cz,.dry=true,.dry_sampled=w->decor_ready,.dry_yaw=yaw,
        .surface_revision=w->surface_revision,.delta_version=w->delta_version,.last_harvest=day>INT_MIN+400?day-400:INT_MIN,
        .stage=PD_STATE_PLANTED,.season=1};
    memcpy(farm->farm_type_id,crop->farmland_id,QLCG_CIV_TYPE_ID);
    memcpy(farm->crop_id,crop->id,QLCG_CIV_TYPE_ID);
    if (charge) {h->food-=3;h->materials-=8;}
    w->civ_economy->revision++;farm_changed(w);return true;
}
static void open_farm(MacroWorld *w,const TerritoryFaction *f,CivHousehold *h,int slot,int day) {
    if (h->farms[slot].active) return;
    int dx,dz;qlcg_civ_farm_offset(qlcg_settlement_yaw(f),slot,&dx,&dz);
    plant_farm(w,f,h,slot,day,f->cx+dx,f->cz+dz,slot==0,true,NULL,NULL);
}
bool qlcg_town_seed_farm(MacroWorld *w,const TerritoryFaction *f,int slot,int cx,int cz,int day,
                         const QlcgCropType *crop,const QlcgFarmlandType *type) {
    return plant_farm(w,f,household(w,f),slot,day,cx,cz,true,false,crop,type);
}
void qlcg_civ_economy_found(MacroWorld *w,const TerritoryFaction *f,int day,int food,int materials) {
    if (!w || !w->civ_economy || !f || !f->active || (unsigned)f->id>=MAX_FACTIONS || household(w,f)) return;
    qlcg_governance_init(w,(TerritoryFaction *)f);
    CivHousehold *h=&w->civ_economy->factions[f->id];
    free(h->stock);
    free(h->warehouse);
    *h=(CivHousehold){.initialized=1,.population=qlcg_civ_npc_count(w,f),.food=food,.materials=materials,
        .last_day=day,.cycle_days=crop_cycle_for(w,f),.deficit={.declined_day=INT_MIN}};
    memcpy(h->uid,f->uid,sizeof(h->uid));
    if (!w->seeding_lots) open_farm(w,f,h,0,day);
    h->cycle_days=food_cycle_for(h,h->cycle_days==90);
    w->civ_economy->revision++;
}
static bool prepare(MacroWorld *w,int day) {
    if (!w->civ_economy) w->civ_economy=calloc(1,sizeof(*w->civ_economy));
    if (!w->civ_economy) return false;
    for (int f=0;f<w->faction_count && f<MAX_FACTIONS;f++) {
        TerritoryFaction *tf=w->factions+f;
        if (!tf->active || tf->id!=f) continue;
        CivHousehold *h=household(w,tf);
        if (h) {
            if (h->start_pending) {
                h->last_day=day;h->start_pending=false;
                for (int j=0;j<QLCG_CIV_FARMS;j++) if (h->farms[j].active)
                    h->farms[j].last_harvest=day>INT_MIN+400?day-400:INT_MIN;
            }
            continue;
        }
        if (!tf->leader_id && !qlcg_civ_npc_count(w,tf)) {
            for (int j=0;j<3;j++) tf->occupations[j]=1;
            tf->leader_id=qlcg_doll_resident_id(tf,0);
        }
        qlcg_civ_economy_found(w,tf,day,2700,72);
    }
    return true;
}

enum { FARM_STRESS_LIMIT=7 };

static void reap_farm(MacroWorld *w,const TerritoryFaction *f,CivHousehold *h,CivFarm *farm,int plot,int day,
                      const QlcgCropType *crop,bool perennial,bool manual) {
    int64_t scale=perennial?farm->age:360;
    int food=(int)((int64_t)crop->annual_food*scale/360),wood=(int)((int64_t)crop->annual_wood*scale/360);
    int fiber=(int)((int64_t)crop->annual_fiber*scale/360);
    if (manual || !qlcg_doll_life_offer_harvest(w,f,plot,day,food,wood,fiber)) {
        add_resource(&h->food,food);add_resource(&h->materials,(int64_t)wood+fiber);
    }
    farm->age=perennial && h->food>=3?0:-1;
    if (farm->age==0) h->food-=3;
    farm->last_harvest=day;farm->stage=PD_STATE_PLANTED;
    if (h->harvests<1000000) h->harvests++;
    w->civ_economy->revision++;
}

static void farm_day(MacroWorld *w,const TerritoryFaction *f,CivHousehold *h,CivFarm *farm,int plot,int day,
                     const QlcgClimateSeason *climate,bool dry,bool perennial,bool can_harvest,QlcgGovResource *forecast) {
    if (!farm->active) return;
    const QlcgCropType *crop=farm_crop(farm);if (!crop) return;
    int old_stage=farm->stage,old_season=farm->season;
    farm->season=climate->season;
    if (!dry) {
        if (farm->age>=0) farm->stage=PD_STATE_WITHERED;
        if (!forecast && (farm->stage!=old_stage || farm->season!=old_season)) farm_changed(w);
        return;
    }
    bool viable=isfinite(climate->temperature) && isfinite(climate->moisture) &&
        climate->temperature>=crop->temperature.min && climate->temperature<=crop->temperature.max &&
        climate->moisture>=crop->moisture.min && climate->moisture<=crop->moisture.max;
    if (!perennial && climate->season==3 && farm->age>0) {
        farm->age=-1;farm->stress_days=0;farm->stage=PD_STATE_PLANTED;
        if (!forecast && (farm->stage!=old_stage || farm->season!=old_season)) farm_changed(w);
        return;
    }
    if (farm->age<0) {
        if (!viable || h->food<3 || (!perennial && climate->season>=2)) {
            if (!forecast && farm->season!=old_season) farm_changed(w);
            return;
        }
        h->food-=3;farm->age=0;farm->stress_days=0;farm->stage=PD_STATE_PLANTED;
        if (!forecast) farm_changed(w);
        return;
    }
    if (!viable) {
        if (farm->stress_days<FARM_STRESS_LIMIT) farm->stress_days++;
        if (farm->stress_days>=FARM_STRESS_LIMIT) {farm->age=-1;farm->stage=PD_STATE_WITHERED;}
        if (!forecast && (farm->stage!=old_stage || farm->season!=old_season)) farm_changed(w);
        return;
    }
    farm->stress_days=0;
    bool harvest=false;
    if (perennial) {
        farm->age++;
        farm->stage=farm->age<crop->continuous_days/4?PD_STATE_SEEDLING:
            farm->age<crop->continuous_days/2?PD_STATE_SUBADULT:
            farm->age<(crop->continuous_days*3+3)/4?PD_STATE_FLOWERING:PD_STATE_FRUITING;
        harvest=farm->age>=crop->continuous_days && day>farm->last_harvest;
    } else {
        if (farm->age<3650) farm->age++;
        if (climate->season==0) farm->stage=PD_STATE_SEEDLING;
        else if (climate->season==1) farm->stage=climate->since_days<climate->until_days?PD_STATE_SUBADULT:PD_STATE_FLOWERING;
        else if (climate->season==2 && (int64_t)day-farm->last_harvest<180) {farm->age=0;farm->stage=PD_STATE_PLANTED;}
        else if (climate->season==2 && farm->age>=crop->maturity_days) {
            farm->stage=PD_STATE_FRUITING;
            harvest=old_stage==PD_STATE_FRUITING && (int64_t)day-farm->last_harvest>=180;
        } else farm->stage=PD_STATE_PLANTED;
    }
    if (harvest && can_harvest) {
        if (!forecast) reap_farm(w,f,h,farm,plot,day,crop,perennial,false);
        else {
            int64_t scale=perennial?farm->age:360;
            int food=(int)((int64_t)crop->annual_food*scale/360);
            int materials=(int)(((int64_t)crop->annual_wood+crop->annual_fiber)*scale/360);
            forecast[GOV_FOOD].produce+=food;
            forecast[GOV_MATERIALS].produce+=materials;
            if (food && day<forecast[GOV_FOOD].next_harvest) forecast[GOV_FOOD].next_harvest=day;
            if (materials && day<forecast[GOV_MATERIALS].next_harvest) forecast[GOV_MATERIALS].next_harvest=day;
            add_resource(&h->food,food);
            farm->last_harvest=day;farm->stage=PD_STATE_PLANTED;
            farm->age=perennial && h->food>=3?0:-1;
            if (farm->age==0) h->food-=3;
        }
    }
    if (!forecast && (farm->stage!=old_stage || farm->season!=old_season)) farm_changed(w);
}

static void mine_forecast(const MacroWorld *w,const TerritoryFaction *f,int ore[3]) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp || !w->cave_geology) return;
    const QlcgCaveVisit *visits[QLCG_LIFE_RESIDENTS];
    int count=0;
    uint32_t members=camp->active_slots&~qlcg_doll_away(camp);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (members&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        const QlcgCaveVisit *visit=&r->cave_visit;
        if (r->controlled || r->placed || r->combat.unconscious || r->role!=DOLL_ROLE_MASON ||
            qlcg_doll_work_blocked(r) || r->cave_mode!=DOLL_CAVE_MINE || !visit->id ||
            qlcg_cave_deposit_spent(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z)) continue;
        bool counted=false;
        for (int j=0;j<count;j++) counted|=visits[j]->id==visit->id && visits[j]->ore_segment==visit->ore_segment &&
            visits[j]->ore_point.x==visit->ore_point.x && visits[j]->ore_point.z==visit->ore_point.z;
        if (counted) continue;
        visits[count++]=visit;
        if (visit->ore_kind==CAVE_ORE_COAL) ore[0]++;
        if (visit->ore_kind==CAVE_ORE_COPPER) ore[1]++;
        if (visit->ore_kind==CAVE_ORE_IRON) ore[2]++;
    }
}

bool qlcg_gov_production(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows,bool forecast) {
    CivHousehold *home=household(w,f);
    if (!home || !valid_flag(w,f)) return false;
    int day=home->last_day;
    if (day>INT_MAX-2440588-7) return false;
    DailyResources crew=daily_resources(w,f,day);
    rows[GOV_FOOD].source=crew.foragers>0;
    rows[GOV_MATERIALS].source=crew.helpers>0 || crew.masons>0 || crew.carpenters>0;
    rows[GOV_ENERGY].source=crew.carpenters>0;
    for (int i=0;i<GOV_RESOURCES_BASE;i++) rows[i].next_harvest=INT_MAX;
    QlcgClimateSeason climates[7];
    if (forecast) {
        CalendarSnapshot date=w->plant_calendar?*w->plant_calendar:(CalendarSnapshot){0};
        for (int j=0;j<7;j++) {
            date.jdn=day+j+1+2440588;date.day_frac=.5;date.utc_offset_min=0;
            qlcg_climate_season_at(w,f->flag_cell,&date,climates+j);
            crew=daily_resources(w,f,day+j+1);
            rows[GOV_FOOD].produce+=crew.gathered;
            rows[GOV_MATERIALS].produce+=crew.materials+(crew.helpers?(crew.helpers+2)/3+((day+j+1)%2==0):0);
            rows[GOV_ENERGY].produce+=crew.energy;
        }
    }
    CivHousehold stock={.food=home->food};
    bool perennial=crop_cycle_for(w,f)==90;
    for (int i=0;i<QLCG_CIV_FARMS;i++) {
        CivFarm farm=home->farms[i];
        const QlcgCropType *crop=farm_crop(&farm);
        if (!crop || !farm_available(w,f,&farm) || !farm_dry(w,f,&farm)) continue;
        rows[GOV_FOOD].source|=crop->annual_food>0;
        rows[GOV_MATERIALS].source|=crop->annual_wood>0 || crop->annual_fiber>0;
        if (!forecast || (!crew.farmers && crew.blocked_farmers)) continue;
        for (int j=0;j<7;j++)
            farm_day((MacroWorld *)w,f,&stock,&farm,i,day+j+1,climates+j,true,perennial,true,rows);
        if (farm.last_harvest==home->farms[i].last_harvest) {
            int remaining=perennial?crop->continuous_days-farm.age:crop->maturity_days-farm.age;
            int season=!perennial && climates[0].season==1?(int)ceilf(climates[0].until_days):0;
            if (!perennial && (climates[0].season==0 || climates[0].season==3)) season+=180;
            int next=day+qlcg_clampi(remaining>season?remaining:season,1,3650);
            if (crop->annual_food && next<rows[GOV_FOOD].next_harvest) rows[GOV_FOOD].next_harvest=next;
            if ((crop->annual_wood || crop->annual_fiber) && next<rows[GOV_MATERIALS].next_harvest)
                rows[GOV_MATERIALS].next_harvest=next;
        }
    }
    return true;
}

void qlcg_gov_stock(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows) {
    const CivHousehold *h=household(w,f);
    if (!h) return;
    uint16_t policy=qlcg_governance_policies(w,f);
    DailyResources rations=daily_resources(w,f,h->last_day);
    rows[GOV_FOOD].stock=h->food;
    rows[GOV_FOOD].reserve=food_reserve_for(w,f,h,rations);
    rows[GOV_MATERIALS].stock=h->materials;
    rows[GOV_MATERIALS].reserve=policy&QLCG_FACTION_POLICY_MATERIALS?24:16;
    rows[GOV_ENERGY].stock=h->energy;
    int daily=qlcg_clampi(rations.adults+building_demand(w,f),0,QLCG_CIV_RESOURCE_MAX);
    rows[GOV_ENERGY].reserve=daily*(policy&QLCG_FACTION_POLICY_ENERGY?14:7);
}

static void base_resources(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows) {
    qlcg_gov_stock(w,f,rows);
    int committed[GOV_RESOURCES_BASE];
    qlcg_gov_reserved(w,f,committed);
    for (int i=0;i<GOV_RESOURCES_BASE;i++) {
        QlcgGovResource *r=rows+i;
        r->committed=committed[i];
        int net=r->reserve+r->committed-r->stock;
        r->need=net>0?net:0;
        r->exportable=net<0?-net:0;
    }
}

void qlcg_governance_balance(const MacroWorld *w,const TerritoryFaction *f,QlcgGovBalance *out) {
    QlcgGovResource rows[GOV_RESOURCES_BASE]={0};
    base_resources(w,f,rows);
    for (int i=0;i<GOV_RESOURCES_BASE;i++) out[i]=(QlcgGovBalance){rows[i].need,rows[i].exportable};
}

size_t qlcg_governance_resources(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows,size_t cap) {
    if (!rows || cap<GOV_RESOURCES_BASE) return 0;
    memset(rows,0,GOV_RESOURCES_BASE*sizeof(*rows));
    memcpy(rows[GOV_FOOD].id,"civ.food",sizeof("civ.food"));
    memcpy(rows[GOV_MATERIALS].id,"civ.materials",sizeof("civ.materials"));
    memcpy(rows[GOV_ENERGY].id,"civ.energy",sizeof("civ.energy"));
    base_resources(w,f,rows);
    qlcg_gov_production(w,f,rows,true);
    size_t count=GOV_RESOURCES_BASE+qlcg_gov_export_items(w,f,rows,rows+GOV_RESOURCES_BASE,cap-GOV_RESOURCES_BASE);
    int ore[3]={0};mine_forecast(w,f,ore);
    if (ore[0]) {rows[GOV_ENERGY].source=true;rows[GOV_ENERGY].produce+=ore[0]*CAVE_COAL_ENERGY;}
    const char *const ids[]={"core:copper_ore","core:iron_ore"};
    for (int i=0;i<2;i++) if (ore[i+1]) {
        size_t at=GOV_RESOURCES_BASE;
        while (at<count && strcmp(rows[at].id,ids[i])) at++;
        if (at==count) {
            if (count==cap) continue;
            rows[count++]=(QlcgGovResource){.item=true,.next_harvest=INT_MAX};
            memcpy(rows[at].id,ids[i],strlen(ids[i])+1);
        }
        rows[at].source=true;rows[at].produce+=ore[i+1];
    }
    return count;
}

static void temple_observance(MacroWorld *w,TerritoryFaction *f,CivHousehold *h,double ms) {
    int offset=qlcg_world_flat(w) || w->circumference<=0?0:qlcg_timezone_offset_min(f->wx,w->circumference);
    double day=floor((ms+offset*60000.)/86400000.);
    int jdn;
    if (!qlcg_unix_day_jdn(day,&jdn)) return;
    if (f->temple_check_jdn==jdn) return;
    QlcgDollCamp calendar={.culture=qlcg_culture_for_faction(w,f)};
    bool feast=qlcg_doll_camp_day_kind(&calendar,ms,offset)==DOLL_DAY_FESTIVAL;
    bool priest=f->occupations[DOLL_JOB_PRIEST]>0;
    if (!feast || priest) f->temple_check_jdn=jdn;
    if (!feast) {
        if (!priest) return;
        int year,month,date;
        qlcg_jdn_to_gregorian(jdn,&year,&month,&date);
        if (month!=1 || date!=1) return;
    }
    if (h->temple_site.blocked && h->temple_site.jdn==jdn &&
        h->temple_site.land==w->territory_revision && h->temple_site.claims==w->claim_revision &&
        h->temple_site.work==w->construction_revision &&
        h->temple_site.farms==w->civ_economy->farm_revision && h->temple_site.caravans==w->caravan_revision) return;
    if (!valid_flag(w,f)) return;
    if (!priest && h->population<capacity_for(w,f,h,true,NULL,daily_resources(w,f,(int)day).foragers)) return;
    float ax,az;
    bool altar=qlcg_lot_altar(w,f,&ax,&az);
    int cx,cz;
    if (altar && priest) return;
    if (!altar && !qlcg_lot_altar_site(w,f,&cx,&cz)) {
        h->temple_site.blocked=true;
        h->temple_site.jdn=jdn;
        h->temple_site.land=w->territory_revision;
        h->temple_site.claims=w->claim_revision;
        h->temple_site.work=w->construction_revision;
        h->temple_site.farms=w->civ_economy->farm_revision;
        h->temple_site.caravans=w->caravan_revision;
        return;
    }
    if (!priest && !qlcg_doll_appoint_priest(w,f,ms)) return;
    f->temple_check_jdn=jdn;
    if (!altar) qlcg_lot_build_altar(w,f,cx,cz,qlcg_hash_u32(qlcg_hash_str(f->uid)^(uint32_t)jdn));
}
void qlcg_civ_temple_observances(MacroWorld *w,double unix_ms) {
    if (!w->opt.artificial_enabled || !isfinite(unix_ms)) return;
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        CivHousehold *h=household(w,f);
        if (h) temple_observance(w,f,h,unix_ms);
    }
}
bool qlcg_civ_economy_update(MacroWorld *w,int previous_day,int current_day,bool simulate) {
    if (!w || current_day==INT_MIN || current_day>INT_MAX-2440588 || current_day<previous_day) return false;
    int baseline=previous_day==INT_MIN?current_day:previous_day;
    if (!prepare(w,baseline)) return false;
    for (int64_t d=(int64_t)baseline+1;simulate && d<=current_day;d++) {
        CalendarSnapshot date=w->plant_calendar?*w->plant_calendar:(CalendarSnapshot){0};
        date.jdn=(int)(d+2440588);date.day_frac=.5;date.utc_offset_min=0;
        for (int f=0;f<w->faction_count && f<MAX_FACTIONS;f++) {
            TerritoryFaction *tf=w->factions+f;CivHousehold *h=household(w,tf);
            if (!h || !tf->active || d<=h->last_day) continue;
            h->last_day=(int)d;
            if (h->deficit.pending && h->deficit.kind==CIV_DEFICIT_RATION && h->deficit.day<d)
                h->deficit.pending=false;
            bool flag_valid=valid_flag(w,tf),farm_owned[QLCG_CIV_FARMS]={false};
            DailyResources rations=daily_resources(w,tf,(int)d);
            h->watch_day=flag_valid && rations.patrol?(int32_t)d:INT_MIN;
            if (flag_valid) {
                qlcg_lot_work_day(w,rations.crew);
                h->work_days=h->work_days<1000000?h->work_days+1:h->work_days;
                open_farm(w,tf,h,0,(int)d);
                if (h->work_days>=6 && h->population>=3) open_farm(w,tf,h,1,(int)d);
                if (farms_count(h)) {
                    QlcgClimateSeason climate;qlcg_climate_season_at(w,tf->flag_cell,&date,&climate);
                    bool perennial=crop_cycle_for(w,tf)==90;
                    h->cycle_days=food_cycle_for(h,perennial);
                    for (int p=0;p<QLCG_CIV_FARMS;p++) if (h->farms[p].active) {
                        CivFarm *farm=h->farms+p;
                        if (!farm_available(w,tf,farm)) continue;
                        farm_owned[p]=farm_dry(w,tf,farm);
                        farm_day(w,tf,h,farm,p,(int)d,&climate,farm_owned[p],perennial,
                                 rations.farmers || !rations.blocked_farmers,NULL);
                    }
                }
                int supplies=rations.helpers?(rations.helpers+2)/3+(d%2==0):0;
                add_resource(&h->materials,supplies+rations.materials);
                add_resource(&h->food,rations.gathered);
                add_resource(&h->energy,rations.energy);
            }
            int energy_need=rations.adults+building_demand(w,tf);
            qlcg_civ_leader_logistics(w,tf,rations.food,energy_need);
            add_resource(&h->energy,-energy_need);
            if (rations.away) {
                QlcgDollLifeCamp *camp=qlcg_doll_roster(w,f,w->life_minute*60000.);
                if (camp) add_resource(&camp->caravan.food,-rations.away);
            }
            if (h->food>=rations.food) {h->food-=rations.food;h->starvation=0;}
            else {
                int need=rations.food-h->food;
                bool hold=qlcg_civ_request_deficit(w,tf,CIV_DEFICIT_RATION,need,0,0,(int)d);
                h->food=0;h->starvation=h->starvation<1000000?h->starvation+1:h->starvation;
                if (!hold && h->starvation%7==0 && h->population>1) {
                    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,tf);
                    if (tf->additional_residents) {tf->additional_residents--;h->population--;}
                    else if (!qlcg_doll_bucket_starve(w,tf)) for (int slot=QLCG_LIFE_RESIDENTS-1;slot>=0;slot--) {
                        int role=slot%DOLL_SETTLEMENT_JOBS;
                        if (camp) {
                            const QlcgDollLifeResident *r=&camp->residents[slot];
                            if (!(camp->active_slots&(1u<<slot)) || (qlcg_doll_away(camp)&(1u<<slot)) ||
                                r->controlled || r->gestation_minutes || qlcg_doll_named(r) ||
                                qlcg_doll_contact_age(r,(int32_t)d)<=7) continue;
                            role=qlcg_doll_job(r->role);
                        } else if (!tf->occupations[role] || (role==0 && tf->occupations[role]==1)) continue;
                        if ((unsigned)role>=DOLL_SETTLEMENT_JOBS || !tf->occupations[role]) continue;
                        tf->occupations[role]--;
                        qlcg_doll_life_sync_population(w,f);
                        h->population=qlcg_civ_npc_count(w,tf);
                        break;
                    }
                }
            }
            h->growth_days=h->growth_days<30?h->growth_days+1:30;
            rations.food+=3;
            if (!tf->rebuilding_host && h->harvests && h->growth_days>=30 &&
                h->population+qlcg_doll_life_reclaim_count(w,tf)<QLCG_LIFE_RESIDENTS && h->population<capacity_for(w,tf,h,flag_valid,farm_owned,rations.foragers) &&
                h->food>=food_reserve_for(w,tf,h,rations)+24 && h->materials>=10 && !h->starvation) {
                h->food-=24;h->materials-=10;h->growth_days=0;
                int role=0;
                for (int j=1;j<DOLL_SETTLEMENT_JOBS;j++) if (j!=DOLL_JOB_PRIEST && tf->occupations[j]<tf->occupations[role]) role=j;
                tf->occupations[role]++;
                h->population=qlcg_civ_npc_count(w,tf);
                qlcg_doll_life_sync_population(w,f);
            }
            temple_observance(w,tf,h,(double)d*86400000.);
            w->civ_economy->revision++;
        }
    }
    for (int f=0;!simulate && f<w->faction_count && f<MAX_FACTIONS;f++) {
        CivHousehold *h=household(w,w->factions+f);
        if (h && current_day>h->last_day) h->last_day=current_day;
    }
    return true;
}

QlcgCivCost qlcg_civ_expand_cost(void) {return (QlcgCivCost){12,8,2};}
QlcgCivCost qlcg_civ_upgrade_cost(int level) {
    level=qlcg_clampi(level+1,1,QLCG_CIV_LEVEL_MAX);
    return (QlcgCivCost){30*level,30*level,3+level/2};
}
static int growth_block(const TerritoryFaction *f,const CivHousehold *h,QlcgCivCost cost,int new_claims) {
    if (!new_claims && f->level>=QLCG_CIV_LEVEL_MAX) return CIV_BLOCK_LEVEL_LIMIT;
    if (new_claims>0 && new_claims>h->population*4+f->level*8-h->expanded) return CIV_BLOCK_LAND_LIMIT;
    if (h->population<cost.population || h->starvation) return CIV_BLOCK_POPULATION;
    return CIV_BLOCK_NONE;
}
static int cost_block_checked(const TerritoryFaction *f,const CivHousehold *h,bool flag_valid,
                              QlcgCivCost cost,bool expansion,int reserve) {
    if (!flag_valid || !h) return CIV_BLOCK_FLAG;
    int reason=growth_block(f,h,cost,expansion?1:0);
    if (reason!=CIV_BLOCK_NONE) return reason;
    if (h->food<cost.food+reserve) return CIV_BLOCK_FOOD;
    if (h->materials<cost.materials) return CIV_BLOCK_MATERIALS;
    return CIV_BLOCK_NONE;
}
static int cost_block(const MacroWorld *w,const TerritoryFaction *f,QlcgCivCost cost,bool expansion) {
    const CivHousehold *h=household(w,f);
    return cost_block_checked(f,h,valid_flag(w,f),cost,expansion,h?food_reserve_for(w,f,h,daily_resources(w,f,h->last_day)):0);
}
int qlcg_civ_economy_expand_block(const MacroWorld *w,const TerritoryFaction *f) {
    return cost_block(w,f,qlcg_civ_expand_cost(),true);
}
int qlcg_civ_economy_upgrade_block(const MacroWorld *w,const TerritoryFaction *f) {
    return cost_block(w,f,qlcg_civ_upgrade_cost(f?f->level:1),false);
}
int qlcg_civ_pay_cost(MacroWorld *w,const TerritoryFaction *f,QlcgCivCost cost,int new_claims,bool growth,
                     bool use_warehouse,bool (*apply)(void *),void *context) {
    CivHousehold *h=household(w,f);
    if (!valid_flag(w,f)) return CIV_BLOCK_FLAG;
    if (!growth && !cost.materials) return !apply || apply(context)?CIV_BLOCK_NONE:CIV_BLOCK_FLAG;
    if (!h) return CIV_BLOCK_FLAG;
    if (growth) {
        int reason=growth_block(f,h,cost,new_claims);
        if (reason!=CIV_BLOCK_NONE) return reason;
    }
    int reserve=growth?qlcg_civ_food_reserve(w,f,h):0;
    int missing_food=cost.food+reserve>h->food?cost.food+reserve-h->food:0;
    int missing_mat=cost.materials>h->materials?cost.materials-h->materials:0;
    if (missing_food || missing_mat) {
        if (!use_warehouse || h->starvation || !qlcg_civ_player_is_leader(w,f) ||
            !qlcg_civ_warehouse_convert_if(w,h,missing_food,missing_mat,apply,context))
            return missing_food?CIV_BLOCK_FOOD:CIV_BLOCK_MATERIALS;
    } else if (apply && !apply(context)) return CIV_BLOCK_FLAG;
    h->food-=cost.food;h->materials-=cost.materials;h->expanded+=new_claims;
    w->civ_economy->revision++;
    return CIV_BLOCK_NONE;
}
static int pay_growth(MacroWorld *w,const TerritoryFaction *f,QlcgCivCost cost,int new_claims) {
    return qlcg_civ_pay_cost(w,f,cost,new_claims,true,false,NULL,NULL);
}
bool qlcg_civ_economy_pay_expand(MacroWorld *w,const TerritoryFaction *f) {
    return pay_growth(w,f,qlcg_civ_expand_cost(),1)==CIV_BLOCK_NONE;
}
bool qlcg_civ_economy_pay_upgrade(MacroWorld *w,const TerritoryFaction *f) {
    return pay_growth(w,f,qlcg_civ_upgrade_cost(f?f->level:1),0)==CIV_BLOCK_NONE;
}
QlcgCivCost qlcg_civ_plan_cost(int work,int new_claims) {
    QlcgCivCost cost=qlcg_civ_expand_cost();
    int64_t materials=(int64_t)work+(int64_t)new_claims*cost.materials;
    cost.materials=materials>INT_MAX?INT_MAX:(int)materials;
    cost.food*=new_claims;
    if (!new_claims) cost.population=0;
    return cost;
}
int qlcg_civ_economy_commit_plan(MacroWorld *w,const TerritoryFaction *f,int work,int new_claims,
                                 bool use_warehouse,bool (*apply)(void *),void *context) {
    if (work<0 || new_claims<0 || new_claims>QLCG_MAX_CHUNK_CLAIMS) return CIV_BLOCK_FLAG;
    QlcgCivCost cost=qlcg_civ_plan_cost(work,new_claims);
    if (!use_warehouse && valid_flag(w,f) && qlcg_civ_materials(w,f)<cost.materials) return CIV_BLOCK_MATERIALS;
    return qlcg_civ_pay_cost(w,f,cost,new_claims,new_claims>0,use_warehouse,apply,context);
}
int qlcg_civ_economy_pay_plan(MacroWorld *w,const TerritoryFaction *f,int work,int new_claims) {
    return qlcg_civ_economy_commit_plan(w,f,work,new_claims,false,NULL,NULL);
}
int qlcg_civ_expansion_budget_used(const MacroWorld *w,const TerritoryFaction *f) {
    const CivHousehold *h=household(w,f);
    return h?h->expanded:0;
}
void qlcg_civ_restore_expansion_budget(MacroWorld *w,const TerritoryFaction *f,int used) {
    CivHousehold *h=household(w,f);
    if(h) h->expanded=used;
}
int qlcg_civ_npc_count(const MacroWorld *w,const TerritoryFaction *f) {
    (void)w;
    int count=f && f->active?f->additional_residents:0;
    if (f && f->active) for (int job=0;job<DOLL_SETTLEMENT_JOBS;job++) count+=f->occupations[job];
    return count;
}

void qlcg_civ_transfer_farm(MacroWorld *w,int cx,int cz,int from,int to) {
    if ((unsigned)from>=(unsigned)w->faction_count || (unsigned)to>=(unsigned)w->faction_count) return;
    CivHousehold *source=household(w,w->factions+from),*target=household(w,w->factions+to);
    if (!source || !target || source==target) return;
    for (int i=0;i<QLCG_CIV_FARMS;i++) if (source->farms[i].active &&
        source->farms[i].cx==cx && source->farms[i].cz==cz) {
        for (int j=0;j<QLCG_CIV_FARMS;j++) {
            if (target->farms[j].active) continue;
            target->farms[j]=source->farms[i];
            source->farms[i]=(CivFarm){0};
            qlcg_civ_economy_invalidate_farms(w,true);
            return;
        }
    }
}

void qlcg_civ_population_changed(MacroWorld *w,const TerritoryFaction *f) {
    CivHousehold *h=household(w,f);
    if (h) { h->population=qlcg_civ_npc_count(w,f); w->civ_economy->revision++; }
}

float qlcg_civ_economy_labor_scale(const MacroWorld *w,const TerritoryFaction *f) {
    const CivHousehold *h=household(w,f);
    if (!h) return 1;
    if (h->starvation) return 0;
    DailyResources r=daily_resources(w,f,h->last_day);
    return fminf(2,(float)(h->population-r.blocked)/3);
}
bool qlcg_civ_economy_has_household(const MacroWorld *w,const TerritoryFaction *f) {
    return household(w,f)!=NULL;
}
uint32_t qlcg_civ_economy_revision(const MacroWorld *w) {
    return w && w->civ_economy?w->civ_economy->revision:0;
}
bool qlcg_civ_economy_snapshot(const MacroWorld *w,const TerritoryFaction *f,QlcgCivEconomySnapshot *out) {
    CivHousehold *h=household(w,f);if (!h || !out) return false;
    DailyResources rations=daily_resources(w,f,h->last_day);
    bool flag_valid=valid_flag(w,f);int reserve=food_reserve_for(w,f,h,rations);
    *out=(QlcgCivEconomySnapshot){h->population,capacity_for(w,f,h,flag_valid,NULL,rations.foragers),h->food,h->materials,h->energy,farms_count(h),
        h->expanded,h->population*4+f->level*8,qlcg_district_chunks(w,f->id),f->level,h->starvation,
        cost_block_checked(f,h,flag_valid,qlcg_civ_expand_cost(),true,reserve),
        cost_block_checked(f,h,flag_valid,qlcg_civ_upgrade_cost(f->level),false,reserve),reserve,rations.food,rations.foragers,rations.adults,building_demand(w,f),rations.carpenters,rations.masons,rations.builders,w->civ_economy->revision,f->placeholder_population+(uint64_t)h->population};
    return true;
}
static const MacroWorld *owner_at(const MacroWorld *w,int cx,int cz,int *local_cx,int *local_cz,int *cell) {
    if (!w) return NULL;
    double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE,lx=x,lz=z;
    const MacroWorld *owner=qlcg_world_flat(w)?qlcg_infinite_resolve(w,x,z,&lx,&lz):w;
    if (!owner || owner->columns<=0 || owner->rows<=0 || owner->circumference<=0) return NULL;
    *local_cx=(int)floor(lx/CHUNK_SIZE);*local_cz=(int)floor(lz/CHUNK_SIZE);
    *cell=qlcg_world_cell_at_wxz(owner,(float)lx,(float)lz);return owner;
}
static bool territory_at(const MacroWorld *w,int cx,int cz,QlcgCivTerritory *out,bool jurisdiction) {
    if (!out) return false;
    memset(out,0,sizeof(*out));
    int lx,lz,cell;const MacroWorld *v=owner_at(w,cx,cz,&lx,&lz,&cell);
    if (!v || cell<0 || cell>=v->cell_count) return false;
    const QlcgChunkClaim *chunk=qlcg_claims_at(v,lx,lz);
    int id=-1,type=0;
    if(chunk) {id=chunk->faction;type=chunk->type;}
    else if(jurisdiction && v->jurisdiction) {
        id=v->districts?qlcg_district_owner(v,lx,lz):
            v->water[cell]!=1 && v->water[cell]!=2?v->jurisdiction[cell]:-1;
        type=QLCG_TERRITORY_CHUNK;
    }
    else if(!v->chunk_claims&&v->claim_faction) {id=v->claim_faction[cell];type=v->claim_type?v->claim_type[cell]:0;}
    if (id<0 || id>=v->faction_count) return false;
    const TerritoryFaction *f=v->factions+id;if (!qlcg_faction_has_territory(f)) return false;
    *out=(QlcgCivTerritory){v,f,lx,lz,cell,type};return true;
}
bool qlcg_civ_territory_at(const MacroWorld *w,int cx,int cz,QlcgCivTerritory *out) {
    return territory_at(w,cx,cz,out,w && w->opt.initial_civ_limit==QLCG_CIV_CONTINUOUS);
}
bool qlcg_civ_jurisdiction_at(const MacroWorld *w,int cx,int cz,QlcgCivTerritory *out) {
    return territory_at(w,cx,cz,out,true);
}
bool qlcg_civ_economy_at(const MacroWorld *w,int cx,int cz,const MacroWorld **owner,
                       const TerritoryFaction **f,QlcgCivEconomySnapshot *out) {
    if (owner) *owner=NULL;if (f) *f=NULL;
    QlcgCivTerritory territory;
    if (!qlcg_civ_jurisdiction_at(w,cx,cz,&territory) || !qlcg_civ_economy_snapshot(territory.owner,territory.faction,out)) return false;
    if (owner) *owner=territory.owner;if (f) *f=territory.faction;return true;
}
static bool farm_plot(const TerritoryFaction *f,const CivFarm *farm,int slot,float yaw,float c,float s,QlcgFarmPlot *out) {
    const QlcgCropType *crop=farm_crop(farm);
    const QlcgFarmlandType *type=crop?qlcg_farmland_type_find(farm->farm_type_id):NULL;
    if (!type) return false;
    float edge_x=fmaxf(0,type->width*.5f-.4f),edge_z=fmaxf(0,type->depth*.5f-.4f);
    float wx=slot?fminf(.8f,edge_x):-edge_x,wz=slot?-edge_z:fminf(.8f,edge_z);
    *out=(QlcgFarmPlot){slot,f->id,farm->cx,farm->cz,0,0,type->width,type->depth,
        wx*c-wz*s,wx*s+wz*c,yaw,farm->stage,farm->season,farm->crop_id,farm->farm_type_id,crop->plant_id};
    return true;
}
int qlcg_civ_farms(const MacroWorld *w,const TerritoryFaction *f,QlcgFarmPlot *out,int capacity) {
    const CivHousehold *h=household(w,f);if (!h || !out || capacity<=0 || !valid_flag(w,f)) return 0;
    float yaw=qlcg_settlement_yaw(f),c=cosf(yaw),s=sinf(yaw);int count=0;
    for (int p=0;p<QLCG_CIV_FARMS && count<capacity;p++) {
        const CivFarm *farm=h->farms+p;if (!farm->active || !owned_chunk(w,f,farm->cx,farm->cz)) continue;
        if (!qlcg_lot_local(w,farm->cx,farm->cz) && farm_plot(f,farm,p,yaw,c,s,out+count)) count++;
    }
    return count;
}
static const CivFarm *farm_at_territory(const QlcgCivTerritory *territory,int *slot) {
    const MacroWorld *owner=territory->owner;const TerritoryFaction *f=territory->faction;
    const CivHousehold *h=household(owner,f);
    if (!h || !valid_flag(owner,f) || (!owner->chunk_claims&&(!owner->water||owner->water[territory->cell]))) return NULL;
    if (!qlcg_world_flat(owner) && fabs(((double)territory->cz+.5)*CHUNK_SIZE)>owner->circumference*.25) return NULL;
    int period=owner->circumference>0?(int)lround(owner->circumference/CHUNK_SIZE):0;
    for (int p=0;p<QLCG_CIV_FARMS;p++) {
        const CivFarm *farm=h->farms+p;if (!farm->active) continue;
        int64_t dx=(int64_t)territory->cx-farm->cx;
        if (territory->cz==farm->cz && (dx==0 || (!qlcg_world_flat(owner) && period>0 && dx%period==0))) {
            if (slot) *slot=p;
            return farm;
        }
    }
    return NULL;
}
static int farm_type_at_territory(const QlcgCivTerritory *territory) {
    const CivFarm *farm=farm_at_territory(territory,NULL);
    const QlcgFarmlandType *type=farm?qlcg_farmland_type_find(farm->farm_type_id):NULL;
    const QlcgCropType *crop=type?qlcg_crop_type_find(farm->crop_id):NULL;
    if (!crop || strcmp(crop->farmland_id,farm->farm_type_id)) return 0;
    return type && qlcg_chunk_is_farm(type->chunk_type)?type->chunk_type:0;
}
bool qlcg_civ_territory_farm(const QlcgCivTerritory *territory,QlcgFarmPlot *out) {
    const QlcgLot *lot=qlcg_lot_local(territory->owner,territory->cx,territory->cz);
    if(lot) return qlcg_lot_farm(lot,territory,out);
    int slot=0;
    const CivFarm *farm=farm_at_territory(territory,&slot);
    if(!farm) return false;
    float yaw=qlcg_settlement_yaw(territory->faction);
    return farm_plot(territory->faction,farm,slot,yaw,cosf(yaw),sinf(yaw),out);
}
bool qlcg_civ_farm_at(const MacroWorld *w,int cx,int cz,QlcgFarmPlot *out) {
    QlcgCivTerritory territory;
    if (!out || !w || !w->opt.artificial_enabled) return false;
    if (qlcg_civ_territory_at(w,cx,cz,&territory)) return qlcg_civ_territory_farm(&territory,out);
    territory=(QlcgCivTerritory){.cx=cx,.cz=cz};
    return qlcg_lot_farm(qlcg_lot_at(w,cx,cz),&territory,out);
}
bool qlcg_civ_reap_at(MacroWorld *world,float wx,float wz,bool commit) {
    int cx=(int)floorf(wx/CHUNK_SIZE),cz=(int)floorf(wz/CHUNK_SIZE);
    QlcgCivTerritory t;
    QlcgFarmPlot plot;
    QlcgFarmSurface surface;
    const QlcgLot *cell=qlcg_lot_at(world,cx,cz);
    const QlcgParcel *p=qlcg_parcel_at(cell,wx-(cx+.5f)*32,wz-(cz+.5f)*32);
    if(p && qlcg_chunk_is_farm(p->type)) {cx+=(int)floor((p->x+32)/32.);cz+=(int)floor((p->z+32)/32.);}
    if (!world || !world->opt.artificial_enabled || !qlcg_civ_territory_at(world,cx,cz,&t) ||
        !qlcg_civ_territory_farm(&t,&plot) || !qlcg_farm_surface_plot(&surface,&plot) ||
        !qlcg_farm_surface_inside(&surface,wx-(cx+.5f)*CHUNK_SIZE,wz-(cz+.5f)*CHUNK_SIZE,0)) return false;
    MacroWorld *owner=(MacroWorld *)t.owner;
    CivHousehold *h=household(owner,t.faction);
    if (!h || !valid_flag(owner,t.faction)) return false;
    const QlcgLot *lot=qlcg_lot_local(owner,t.cx,t.cz);
    if (lot) {
        if (!plot_footprint_dry(owner,t.cx,t.cz,&plot) ||
            !qlcg_lot_reap(owner,&t,lot,&plot,commit)) return false;
        if (commit && world!=owner) qlcg_civ_economy_invalidate_farms(world,false);
        return true;
    }
    CivFarm *farm=&h->farms[plot.plot];
    const QlcgCropType *crop=farm_crop(farm);
    if (!crop || farm->stage!=PD_STATE_FRUITING || farm->last_harvest>=h->last_day ||
        !farm_dry(owner,t.faction,farm)) return false;
    if (commit) {
        reap_farm(owner,t.faction,h,farm,plot.plot,h->last_day,crop,crop_cycle_for(owner,t.faction)==90,true);
        farm_changed(owner);
        if (world!=owner) qlcg_civ_economy_invalidate_farms(world,false);
    }
    return true;
}
int qlcg_civ_farm_chunk_type(const MacroWorld *w,int cx,int cz) {
    QlcgCivTerritory territory;
    if (!w || !w->opt.artificial_enabled) return 0;
    bool owned=qlcg_civ_territory_at(w,cx,cz,&territory);
    const QlcgLot *lot=owned?qlcg_lot_local(territory.owner,territory.cx,territory.cz):qlcg_lot_at(w,cx,cz);
    if (lot) return qlcg_lot_farm_type(lot);
    return owned?farm_type_at_territory(&territory):0;
}
int qlcg_civ_artificial_chunk_type(const MacroWorld *w,int cx,int cz,int known_farm_type) {
    QlcgCivTerritory territory;
    if (!w || !w->opt.artificial_enabled || !qlcg_civ_territory_at(w,cx,cz,&territory) ||
        !territory.owner->opt.artificial_enabled || !territory.type) return 0;
    if (!territory.owner->chunk_claims) {
        if (!qlcg_claims_canonical(territory.owner,&territory.cx,territory.cz)) return 0;
        if (territory.type==QLCG_CENTER_CHUNK &&
            (territory.cx!=territory.faction->cx || territory.cz!=territory.faction->cz))
            territory.type=QLCG_TERRITORY_CHUNK;
    }
    if (territory.type==QLCG_CENTER_CHUNK) return QLCG_CHUNK_COMMUNITY_CENTER;
    const QlcgLot *lot=qlcg_lot_local(territory.owner,territory.cx,territory.cz);
    if (lot) {
        int farm=qlcg_lot_farm_type(lot);if(farm) return farm;
        if (qlcg_lot_is_private_residence(territory.owner,territory.cx,territory.cz,lot))
            return QLCG_CHUNK_PRIVATE_RESIDENCE;
        return QLCG_CHUNK_OWNED;
    }
    if (known_farm_type<0) known_farm_type=farm_type_at_territory(&territory);
    return qlcg_chunk_is_farm(known_farm_type)?known_farm_type:QLCG_CHUNK_OWNED;
}
uint32_t qlcg_civ_farms_revision(const MacroWorld *w) {return w && w->civ_economy?w->civ_economy->farm_revision:0;}
const char *qlcg_civ_economy_block_name(int block) {
    static const char *keys[]={
        [CIV_BLOCK_NONE] = "civ.block.ready",
        [CIV_BLOCK_FLAG] = "civ.block.noFlag",
        [CIV_BLOCK_FOOD] = "civ.block.food",
        [CIV_BLOCK_MATERIALS] = "civ.block.materials",
        [CIV_BLOCK_POPULATION] = "civ.block.population",
        [CIV_BLOCK_LAND_LIMIT] = "civ.block.expansion",
        [CIV_BLOCK_LEVEL_LIMIT] = "civ.block.maximum",
    };
    return tr(block >= 0 && block < (int)(sizeof(keys) / sizeof(*keys)) ? keys[block] : "civ.block.unknown");
}

static void fields_household(QlCodec *io,CivHousehold *h) {
    qlcg_io_bytes(io,h->uid,17);
    h->initialized=qlcg_io_i32(io,h->initialized);h->population=qlcg_io_i32(io,h->population);
    h->food=qlcg_io_i32(io,h->food);
    h->materials=qlcg_io_i32(io,h->materials);
    h->energy=qlcg_io_i32(io,h->energy);
    h->last_day=qlcg_io_i32(io,h->last_day);h->starvation=qlcg_io_i32(io,h->starvation);
    h->growth_days=qlcg_io_i32(io,h->growth_days);h->work_days=qlcg_io_i32(io,h->work_days);h->expanded=qlcg_io_i32(io,h->expanded);
    h->harvests=qlcg_io_i32(io,h->harvests);
    h->cycle_days=qlcg_io_i32(io,h->cycle_days);
    int slots=2;
    {
        h->start_pending=qlcg_io_bool(io,h->start_pending);
        if (!io->reading) for (int p=2;p<QLCG_CIV_FARMS;p++) if (h->farms[p].active) slots=p+1;
        slots=(int)qlcg_io_uint(io,slots,1);
        if (slots>QLCG_CIV_FARMS) {io->ok=false;return;}
    }
    for (int p=0;p<slots;p++) {
        CivFarm *farm=h->farms+p;
        farm->active=qlcg_io_i32(io,farm->active);farm->cx=qlcg_io_i32(io,farm->cx);farm->cz=qlcg_io_i32(io,farm->cz);
        farm->age=qlcg_io_i32(io,farm->age);farm->last_harvest=qlcg_io_i32(io,farm->last_harvest);
        farm->stage=qlcg_io_i32(io,farm->stage);farm->season=qlcg_io_i32(io,farm->season);
        qlcg_io_string(io,farm->farm_type_id,QLCG_CIV_TYPE_ID);
        qlcg_io_string(io,farm->crop_id,QLCG_CIV_TYPE_ID);
        farm->stress_days=qlcg_io_i32(io,farm->stress_days);
    }
}
bool qlcg_civ_type_id_valid(const char *id) {
    size_t length=0;
    for (;length<QLCG_CIV_TYPE_ID && id[length];length++)
        if ((unsigned char)id[length]<33 || (unsigned char)id[length]>126) return false;
    return length>0 && length<QLCG_CIV_TYPE_ID;
}
static bool type_id_valid(const char *id) {return qlcg_civ_type_id_valid(id);}
const QlcgCivStockEntry *qlcg_civ_stock(const MacroWorld *w,const TerritoryFaction *f,size_t *count) {
    const CivHousehold *h=household(w,f);
    if (count) *count=h?h->stock_count:0;
    return h?h->stock:NULL;
}
static int stock_position(const CivHousehold *h,QlcgCivStockKind kind,const char *id) {
    int lo=0,hi=h->stock_count;
    while (lo<hi) {
        int mid=lo+(hi-lo)/2;
        const QlcgCivStockEntry *entry=h->stock+mid;
        if (entry->kind<kind || (entry->kind==kind && strcmp(entry->id,id)<0)) lo=mid+1;
        else hi=mid;
    }
    return lo;
}
static int stock_limit(QlcgCivStockKind kind,const char *id) {
    return kind==CIV_RARE_ITEM && qlcg_civ_ore_item_id(id)?QLCG_WAREHOUSE_STACK_MAX:QLCG_CIV_RESOURCE_MAX;
}

bool qlcg_civ_stock_change_raw(CivHousehold *h,QlcgCivStockKind kind,const char *id,int delta) {
    if (!h || (unsigned)kind>CIV_RARE_ITEM || !id || !type_id_valid(id)) return false;
    int at=stock_position(h,kind,id);
    bool exists=at<h->stock_count && h->stock[at].kind==kind && !strcmp(h->stock[at].id,id);
    int64_t amount=(int64_t)(exists?h->stock[at].amount:0)+delta;
    if (amount<0 || amount>stock_limit(kind,id)) return false;
    if (!delta) return true;
    if (!exists) {
        if (h->stock_count==UINT16_MAX) return false;
        QlcgCivStockEntry *entries=realloc(h->stock,(h->stock_count+1)*sizeof(*entries));
        if (!entries) return false;
        h->stock=entries;
        memmove(entries+at+1,entries+at,(h->stock_count-at)*sizeof(*entries));
        entries[at].kind=kind;strcpy(entries[at].id,id);
        h->stock_count++;
    }
    if (amount) h->stock[at].amount=(int)amount;
    else {
        h->stock_count--;
        memmove(h->stock+at,h->stock+at+1,(h->stock_count-at)*sizeof(*h->stock));
    }
    return true;
}
bool qlcg_civ_stock_change(MacroWorld *w,const TerritoryFaction *f,QlcgCivStockKind kind,const char *id,int delta) {
    CivHousehold *h=household(w,f);
    bool ok=kind==CIV_RARE_ITEM && qlcg_civ_ore_item_id(id)?
        qlcg_civ_warehouse_change_ore(h,id,delta):qlcg_civ_stock_change_raw(h,kind,id,delta);
    if (ok && delta) w->civ_economy->revision++;
    return ok;
}
static bool projected_stock(const QlcgCivStockEntry *entry) {
    return entry->kind==CIV_RARE_ITEM && qlcg_civ_ore_item_id(entry->id);
}

static void stock_fields(QlCodec *io,CivHousehold *h) {
    uint16_t count=h->stock_count;
    if (!io->reading) {
        for (int i=0;i<h->stock_count;i++) if (projected_stock(h->stock+i)) count--;
    }
    count=(uint16_t)qlcg_io_uint(io,count,2);
    if (io->reading) {
        const size_t entry_bytes=1+2+sizeof(h->stock->id)+4;
        if (!io->ok || count>(io->limit-io->bytes)/entry_bytes ||
            (count && !(h->stock=calloc(count,sizeof(*h->stock))))) {io->ok=false;return;}
        h->stock_count=count;
    }
    const QlcgCivStockEntry *previous=NULL;
    for (int i=0;io->ok && i<h->stock_count;i++) {
        QlcgCivStockEntry *entry=h->stock+i;
        if (!io->reading && projected_stock(entry)) continue;
        entry->kind=(QlcgCivStockKind)qlcg_io_uint(io,entry->kind,1);
        qlcg_io_string(io,entry->id,sizeof(entry->id));
        entry->amount=qlcg_io_i32(io,entry->amount);
        if ((unsigned)entry->kind>CIV_RARE_ITEM || !type_id_valid(entry->id) || entry->amount<=0 ||
            entry->amount>stock_limit(entry->kind,entry->id) || projected_stock(entry) ||
            (previous && (previous->kind>entry->kind ||
            (previous->kind==entry->kind && strcmp(previous->id,entry->id)>=0)))) io->ok=false;
        previous=entry;
    }
}
int qlcg_civ_materials(const MacroWorld *w,const TerritoryFaction *f) {
    const CivHousehold *h=household(w,f);
    return h?h->materials:0;
}
static bool change_balance(MacroWorld *w,int *stock,int delta) {
    int64_t amount=(int64_t)*stock+delta;
    if (amount<0 || amount>QLCG_CIV_RESOURCE_MAX) return false;
    *stock=(int)amount;
    if (delta) w->civ_economy->revision++;
    return true;
}
bool qlcg_civ_materials_change(MacroWorld *w,const TerritoryFaction *f,int delta) {
    CivHousehold *h=household(w,f);
    return h && change_balance(w,&h->materials,delta);
}
bool qlcg_civ_energy_change(MacroWorld *w,const TerritoryFaction *f,int delta) {
    CivHousehold *h=household(w,f);
    return h && change_balance(w,&h->energy,delta);
}
bool qlcg_civ_food_transfer(MacroWorld *w,const TerritoryFaction *f,int *carried,int amount) {
    CivHousehold *h=household(w,f);
    if (!h || !carried) return false;
    int64_t stock=(int64_t)h->food-amount,cargo=(int64_t)*carried+amount;
    if (stock<0 || stock>QLCG_CIV_RESOURCE_MAX || cargo<0 || cargo>QLCG_CIV_RESOURCE_MAX) return false;
    h->food=(int)stock;*carried=(int)cargo;
    if (amount) w->civ_economy->revision++;
    return true;
}
bool qlcg_civ_submit(MacroWorld *w,const TerritoryFaction *f,Inventory *inv,InventoryPosition position) {
    CivHousehold *h=household(w,f);
    if (!h || !inv || !valid_flag(w,f) || !f->is_player) return false;
    const InventoryItemInfo *item=inventory_item_info(inventory_at(inv,&position));
    Inventory next=*inv;
    if (!item || (!item->food && !item->materials && !item->energy && !item->stock_id) ||
        !inventory_discard(&next,position)) return false;
    if (item->stock_id) {
        if (!qlcg_civ_stock_change(w,f,CIV_RARE_ITEM,item->stock_id,1)) return false;
    } else {
        if (h->food>QLCG_CIV_RESOURCE_MAX-item->food || h->materials>QLCG_CIV_RESOURCE_MAX-item->materials ||
            h->energy>QLCG_CIV_RESOURCE_MAX-item->energy) return false;
        h->food+=item->food;h->materials+=item->materials;h->energy+=item->energy;
        w->civ_economy->revision++;
    }
    *inv=next;
    return true;
}
static bool valid_household(const CivHousehold *h) {
    if (h->uid[16] || h->initialized!=1 || h->population<0 || h->population>QLCG_TOWN_RESIDENTS ||
        h->food<0 || h->food>QLCG_CIV_RESOURCE_MAX || h->materials<0 || h->materials>QLCG_CIV_RESOURCE_MAX ||
        h->energy<0 || h->energy>QLCG_CIV_RESOURCE_MAX || h->starvation<0 || h->starvation>1000000 ||
        h->last_day==INT_MIN || h->last_day>INT_MAX-2440588 ||
        h->growth_days<0 || h->growth_days>30 || h->work_days<0 || h->work_days>1000000 || h->expanded<0 || h->expanded>1000000 ||
        h->harvests<0 || h->harvests>1000000 || h->cycle_days<1 || h->cycle_days>3650) return false;
    for (int p=0;p<QLCG_CIV_FARMS;p++) {
        const CivFarm *farm=h->farms+p;
        if (farm->active<0 || farm->active>1 || farm->age<-1 || farm->age>3650 ||
            farm->stage<0 || farm->stage>PD_STATE_WITHERED || farm->season<0 || farm->season>3 ||
            farm->stress_days<0 || farm->stress_days>FARM_STRESS_LIMIT ||
            (farm->age<0 && farm->stage!=PD_STATE_PLANTED && farm->stage!=PD_STATE_WITHERED) ||
            (farm->active && (farm->last_harvest>h->last_day || !type_id_valid(farm->farm_type_id) || !type_id_valid(farm->crop_id)))) return false;
    }
    return true;
}
static void compact_warehouse_entry(QlCodec *io,QlcgWarehouseEntry *e,const QlcgWarehouseEntry *prev) {
    enum { WH_WEAR=1, WH_PLAYER=2, WH_ALL_PLAYER=4, WH_FLAGS=8 };
    bool same=prev && !strcmp(prev->id,e->id);
    unsigned size=(unsigned)qlcg_io_uint(io,same?0:strlen(e->id),1);
    if (size>=sizeof(e->id) || (!size && !prev)) {io->ok=false;return;}
    if (size) {
        qlcg_io_bytes(io,e->id,size);
        if (io->reading && memchr(e->id,'\0',size)) io->ok=false;
    } else if (io->reading) memcpy(e->id,prev->id,sizeof(e->id));

    unsigned flags=(e->wear?WH_WEAR:0)|(e->flags?WH_FLAGS:0)|
        (e->player_count==e->count?WH_ALL_PLAYER:e->player_count?WH_PLAYER:0);
    flags=(unsigned)qlcg_io_uint(io,flags,1);
    if (flags>15 || (flags&(WH_PLAYER|WH_ALL_PLAYER))==(WH_PLAYER|WH_ALL_PLAYER)) {io->ok=false;return;}
    e->count=(uint32_t)qlcg_io_uint(io,e->count,4);
    if (flags&WH_WEAR) e->wear=(uint16_t)qlcg_io_uint(io,e->wear,2);
    if (flags&WH_FLAGS) e->flags=(uint16_t)qlcg_io_uint(io,e->flags,2);
    if (flags&WH_PLAYER) e->player_count=(uint32_t)qlcg_io_uint(io,e->player_count,4);
    if (flags&WH_ALL_PLAYER) e->player_count=e->count;
}

static void warehouse_fields(QlCodec *io,CivHousehold *h) {
    uint32_t count=(uint32_t)qlcg_io_uint(io,h->warehouse_count,4);
    if (io->reading) {
        const size_t entry_min=6;
        if (!io->ok || count>(io->limit-io->bytes)/entry_min) {io->ok=false;return;}
    }
    const QlcgWarehouseEntry *prev=NULL;
    for (uint32_t i=0;io->ok && i<count;i++) {
        QlcgWarehouseEntry e=io->reading?(QlcgWarehouseEntry){0}:h->warehouse[i];
        compact_warehouse_entry(io,&e,prev);
        if (!type_id_valid(e.id) || !e.count || e.count>QLCG_WAREHOUSE_STACK_MAX || e.player_count>e.count) io->ok=false;
        if (io->ok && prev) {
            int cmp=strcmp(prev->id,e.id);
            if (cmp>0 || (!cmp && prev->wear>=e.wear)) io->ok=false;
        }
        if (io->ok) {
            const InventoryItemInfo *info=inventory_item_info(inventory_item_find(e.id));
            if (info && e.wear>inventory_wear_limit(info)) io->ok=false;
        }
        if (io->ok && io->reading) {
            if (!qlcg_civ_warehouse_reserve(h,i+1)) {io->ok=false;return;}
            h->warehouse[i]=e;
            h->warehouse_count++;
        }
        if (io->ok) prev=h->warehouse+i;
    }
}

bool qlcg_civ_economy_write(FILE *file,const MacroWorld *w) {
    unsigned count=0;
    int ids[MAX_FACTIONS];
    for (int i=0;w && i<w->faction_count && i<MAX_FACTIONS;i++)
        if (household(w,w->factions+i)) ids[count++]=i;
    long begin=qlcg_section_begin_ver(file,"ECON",QLCG_CIV_ECON_SAVE_VERSION);
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    qlcg_io_uint(&io,count,4);
    for (unsigned k=0;k<count && io.ok;k++) {
        int id=ids[k];
        CivHousehold copy=*household(w,w->factions+id);
        qlcg_io_uint(&io,id,4);fields_household(&io,&copy);stock_fields(&io,&copy);
        warehouse_fields(&io,&copy);
    }
    return io.ok && qlcg_section_finish(file,begin);
}

static bool economy_read(QlCodec io,MacroWorld *w) {
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>MAX_FACTIONS) return false;
    struct CivEconomy *made=w?calloc(1,sizeof(*made)):NULL;
    if (w && !made) return false;
    int previous=-1,recovered_day=INT_MIN;
    for (uint32_t n=0;n<count && io.ok;n++) {
        uint32_t id=(uint32_t)qlcg_io_uint(&io,0,4);
        if (id>=MAX_FACTIONS || (int)id<=previous) {io.ok=false;break;}
        CivHousehold scratch={0};
        previous=(int)id;CivHousehold *h=made?&made->factions[id]:&scratch;
        h->deficit.declined_day=INT_MIN;
        fields_household(&io,h);
        if (io.ok) stock_fields(&io,h);
        if (io.ok) warehouse_fields(&io,h);
        if (io.ok) io.ok=qlcg_civ_warehouse_rebuild_ore_stock(h);
        if (!valid_household(h) || (w && (id>=(uint32_t)w->faction_count || memcmp(h->uid,w->factions[id].uid,17) ||
            (!h->start_pending && w->last_civ_day!=INT_MIN && h->last_day>w->last_civ_day)))) io.ok=false;
        if (io.ok && w) {
            if (!h->start_pending && h->last_day>recovered_day) recovered_day=h->last_day;
            int width=w->equator_chunks>0?w->equator_chunks:(int)lroundf(w->circumference/CHUNK_SIZE);
            for (int p=0;p<QLCG_CIV_FARMS;p++) if (h->farms[p].active) {
                int cx=h->farms[p].cx,cz=h->farms[p].cz;
                if (fabs((double)cx)>width/2.+1. || !qlcg_claims_canonical(w,&cx,cz)) io.ok=false;
            }
        }
        if (!made) {free(scratch.stock);free(scratch.warehouse);}
    }
    bool ok=io.ok && io.bytes==io.limit;
    if (ok && w) {
        made->farm_revision=qlcg_civ_farms_revision(w)+1;made->revision=w->civ_economy?w->civ_economy->revision+1:1;
        qlcg_civ_economy_free(w);w->civ_economy=made;made=NULL;
        for (int i=0;i<w->faction_count;i++) {
            TerritoryFaction *f=w->factions+i;
            const CivHousehold *h=household(w,f);
            if (!h || !h->population || f->leader_id || qlcg_civ_npc_count(w,f)) continue;
            for (int j=0;j<h->population;j++) f->occupations[j%3]++;
            f->leader_id=qlcg_doll_resident_id(f,0);
        }
        if (w->last_civ_day==INT_MIN) w->last_civ_day=recovered_day;
    }
    if (made) for (int i=0;i<MAX_FACTIONS;i++) {free(made->factions[i].stock);free(made->factions[i].warehouse);}
    free(made);return ok;
}
bool qlcg_civ_economy_read(FILE *file,long limit,MacroWorld *w) {
    long end;
    uint32_t version;
    if (!qlcg_section_open_ver(file,"ECON",limit,QLCG_CIV_ECON_SAVE_VERSION,&version,&end) || version!=QLCG_CIV_ECON_SAVE_VERSION) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    return economy_read(io,w) && ftell(file)==end;
}

bool qlcg_civ_economy_read_mem(const void *data,size_t size,MacroWorld *w) {
    if (!data || size>QLCG_FILE_LIMIT) return false;
    return economy_read(qlcg_codec_mem((void *)data,true,size),w);
}
