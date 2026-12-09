#include "doll_life_save_internal.h"
#include "doll_population.h"
#include "systems/inventory/inventory_save.h"
#include "systems/world/world_infinite.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <string.h>

void qlcg_doll_save_reclaim_fields(QlCodec *io,QlcgDollLifeCamp *camp) {
    uint32_t mask=qlcg_doll_save_resident_mask(io,camp->reclaim_slots);
    if (mask&camp->active_slots) {io->ok=false;return;}
    camp->reclaim_slots=mask;
    for (int i=0;io->ok && i<QLCG_LIFE_RESIDENTS;i++) if (mask&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (io->reading) *r=(QlcgDollLifeResident){0};
        inventory_save_fields(io,&r->inventory);
        if (!inventory_has_items(&r->inventory)) io->ok=false;
    }
}

static unsigned demographics_fields(QlCodec *io,QlcgDollCampDemographics *people) {
    unsigned total=0;
    for (int band=0;band<DOLL_AGE_BANDS;band++) for (int pregnant=0;pregnant<2;pregnant++) {
        uint8_t *count=&people->count[band][pregnant];
        *count=(uint8_t)qlcg_io_uint(io,*count,1);
        total+=*count;
    }
    if (total>QLCG_LIFE_RESIDENTS) io->ok=false;
    return total;
}

unsigned qlcg_doll_save_demographics_fields(QlCodec *io,QlcgDollCampDemographics *people) {
    return demographics_fields(io,people);
}

static unsigned bucket_fields(QlCodec *io,QlcgDollLifeCamp *c) {
    c->bucket_count=(uint8_t)qlcg_io_uint(io,c->bucket_count,1);
    if (c->bucket_count>QLCG_LIFE_RESIDENTS) {io->ok=false;return 0;}
    if (c->bucket_count) c->bucket_day=qlcg_io_i32(io,c->bucket_day);
    unsigned people=0;
    for (unsigned i=0;i<c->bucket_count && io->ok;i++) {
        QlcgDollPopulationBucket *b=c->buckets+i;
        b->age=(uint8_t)qlcg_io_uint(io,b->age,1);
        b->job=(uint8_t)qlcg_io_uint(io,b->job,1);
        b->pregnant=(uint8_t)qlcg_io_uint(io,b->pregnant,1);
        b->health=(uint8_t)qlcg_io_uint(io,b->health,1);
        b->count=(uint8_t)qlcg_io_uint(io,b->count,1);
        for (unsigned k=0;k<i;k++) {
            const QlcgDollPopulationBucket *a=c->buckets+k;
            if (a->age==b->age && a->job==b->job && a->pregnant==b->pregnant && a->health==b->health)
                io->ok=false;
        }
        people+=b->count;
        if (!b->count || people>QLCG_LIFE_RESIDENTS || b->age>=DOLL_AGE_BANDS ||
            b->job>=DOLL_SETTLEMENT_JOBS || b->pregnant>1 || b->health>=DOLL_HEALTH_BANDS) io->ok=false;
    }
    return people;
}

unsigned qlcg_doll_save_bucket_fields(QlCodec *io,QlcgDollLifeCamp *c) {
    return bucket_fields(io,c);
}

static bool crop_present(const QlcgDollLifeHarvest *crop) {
    return crop->day || crop->food || crop->wood || crop->fiber || crop->pending;
}

static void crop_fields(QlCodec *io,QlcgDollLifeHarvest *crop) {
    crop->day=qlcg_io_i32(io,crop->day);
    crop->food=qlcg_io_i32(io,crop->food);
    crop->wood=qlcg_io_i32(io,crop->wood);
    crop->fiber=qlcg_io_i32(io,crop->fiber);
    crop->pending=qlcg_io_bool(io,crop->pending);
    if (crop->food<0 || crop->wood<0 || crop->fiber<0 ||
        crop->food>QLCG_CIV_RESOURCE_MAX || crop->wood>QLCG_CIV_RESOURCE_MAX ||
        crop->fiber>QLCG_CIV_RESOURCE_MAX) io->ok=false;
}

static void crops_fields(QlCodec *io,QlcgDollLifeHarvest *crops) {
    int count=0;
    if (!io->reading) for (int i=0;i<QLCG_CIV_FARMS;i++) count+=crop_present(crops+i);
    count=(int)qlcg_io_uint(io,count,1);
    if (count>QLCG_CIV_FARMS) {io->ok=false;return;}
    int previous=-1;
    for (int n=0;n<count && io->ok;n++) {
        int index=previous+1;
        if (!io->reading) while (!crop_present(crops+index)) index++;
        index=(int)qlcg_io_uint(io,index,1);
        if (index<=previous || index>=QLCG_CIV_FARMS) {io->ok=false;return;}
        crop_fields(io,crops+index);
        if (!crop_present(crops+index)) io->ok=false;
        previous=index;
    }
}

void qlcg_doll_save_camp_fields(QlCodec *io,QlcgDollLifeCamp *c) {
    c->faction_id=qlcg_io_i32(io,c->faction_id);
    qlcg_io_string(io,c->faction_uid,sizeof(c->faction_uid));
    c->last_minute=qlcg_doll_save_minute_field(io,c->last_minute);
    c->tier=(uint8_t)qlcg_io_uint(io,c->tier,1);
    c->chair_owner=(uint32_t)qlcg_io_uint(io,c->chair_owner,4);
    c->guard_owner=(uint32_t)qlcg_io_uint(io,c->guard_owner,4);
    c->guard_day=qlcg_io_i32(io,c->guard_day);
    c->chair_yaw=qlcg_io_f32(io,c->chair_yaw);
    c->chair_x=qlcg_io_f32(io,c->chair_x);
    c->chair_z=qlcg_io_f32(io,c->chair_z);
    c->revision=(uint32_t)qlcg_io_uint(io,c->revision,4);
    c->meals=(uint32_t)qlcg_io_uint(io,c->meals,4);
    c->teas=(uint32_t)qlcg_io_uint(io,c->teas,4);
    c->shifts=(uint32_t)qlcg_io_uint(io,c->shifts,4);
    c->harvests=(uint32_t)qlcg_io_uint(io,c->harvests,4);
    if (c->faction_id<0 || c->faction_id>=MAX_FACTIONS || !c->faction_uid[0] || c->tier>DOLL_LIFE_DORMANT) io->ok=false;
    crops_fields(io,c->crops);
}

void qlcg_doll_save_clock_fields(QlCodec *io,const MacroWorld *source,MacroWorld *destination) {
    qlcg_io_bool(io,true);
    bool ready=qlcg_io_bool(io,source && source->life_clock_ready);
    int64_t minute=qlcg_doll_save_minute_field(io,source?source->life_minute:0);
    double days=qlcg_io_f64(io,source?source->life_days:0);
    uint32_t serial=(uint32_t)qlcg_io_uint(io,source?source->independent_serial:0,4);
    uint64_t clan_serial=qlcg_io_uint(io,source?source->clan_serial:0,8);
    QlcgDollRef ref=source?source->saved_host:(QlcgDollRef){0};
    ref.id=(uint32_t)qlcg_io_uint(io,ref.id,4);
    ref.plane_x=qlcg_io_i32(io,ref.plane_x);ref.plane_z=qlcg_io_i32(io,ref.plane_z);
    qlcg_io_string(io,ref.camp_uid,sizeof(ref.camp_uid));
    if (days<0) io->ok=false;
    if (destination) {
        destination->life_clock_ready=ready;destination->life_minute=minute;destination->life_days=days;
        destination->independent_serial=serial;destination->saved_host=ref;
        destination->clan_serial=clan_serial;
    }
}

void qlcg_doll_save_restore_sim_clock(QlCodec *io,MacroWorld *stage,QlcgDollLifeResident *r) {
    if (!r->sim_ready) {
        r->last_sim_minute=stage->life_minute;
        r->sim_ready=stage->life_clock_ready;
    }
    if (stage->life_clock_ready && r->last_sim_minute>stage->life_minute) io->ok=false;
    if (r->contact_order>stage->doll_contact_order) stage->doll_contact_order=r->contact_order;
}

static bool refill_impl(MacroWorld *world,QlcgDollLifeCamp *c,uint32_t retained,int64_t minute,
                        QlcgDollCampDemographics *people,unsigned fillers) {
    TerritoryFaction *f=&world->factions[c->faction_id];
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];memcpy(remaining,f->occupations,sizeof(remaining));
    for (unsigned i=0;i<c->bucket_count;i++) {
        const QlcgDollPopulationBucket *b=c->buckets+i;
        if (b->count>remaining[b->job]) return false;
        remaining[b->job]-=b->count;
    }
    bool leader=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (retained&(1u<<i)) {
        QlcgDollLifeResident *r=c->residents+i;
        int job=qlcg_doll_job(r->role);
        if (job<0 || !remaining[job]) return false;
        remaining[job]--;
        if (r->id==f->leader_id) leader=true;
    }
    if (f->leader_id && !leader) return false;
    uint32_t seed=qlcg_infinite_seed(world->opt.seed,world->opt.plane_x,world->opt.plane_z)^qlcg_hash_str(f->uid)^qlcg_hash_u32((uint32_t)minute)^qlcg_hash_u32((uint32_t)((uint64_t)minute>>32));
    c->active_slots=retained;
    unsigned filled[DOLL_SETTLEMENT_JOBS]={0};
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (!((retained|c->reclaim_slots)&(1u<<i))) {
        int role=qlcg_doll_next_job(remaining,i);
        if (role<0) {c->residents[i]=(QlcgDollLifeResident){0};continue;}
        QlcgDollLifeResident *r=c->residents+i;
        r->name[0]=0;r->role=(uint8_t)qlcg_doll_job_role(role);
        r->seat_slot=-1;r->home_slot=-1;
        uint32_t rng=qlcg_hash_u32(seed^qlcg_hash_u32(filled[role]++ + role*QLCG_LIFE_RESIDENTS));
        rng=qlcg_doll_refill_identity(c,r,rng);
        if (people) {
            if (!qlcg_doll_sample_demographics(people,fillers,&rng,r)) return false;
            fillers--;
        }
        double avail=r->max_days-r->age_days;
        double target=avail>180.0?avail:fmin(r->max_days,180.0+fmax(0.0,avail));
        double spread=fmax(60.0,target*0.15);
        double draw=target+(qlcg_rand01(&rng)*2.0-1.0)*spread;
        r->durability=qlcg_clampd(round(draw),1.0,r->max_days);
        r->partner_id=0;r->closeness=0;
        r->sim_ready=true;r->last_sim_minute=minute;r->last_contact_day=INT32_MIN;
        remaining[role]--;c->active_slots|=1u<<i;
    }
    qlcg_doll_repair_links(c);
    for (int job=0;job<DOLL_SETTLEMENT_JOBS;job++) if (remaining[job]) return false;
    return !fillers;
}

bool qlcg_doll_save_refill_demographics(MacroWorld *world,QlcgDollLifeCamp *c,uint32_t retained,int64_t minute,
                                        QlcgDollCampDemographics *people,unsigned fillers) {
    return refill_impl(world,c,retained,minute,people,fillers);
}

bool qlcg_doll_save_refill(MacroWorld *world,QlcgDollLifeCamp *c,uint32_t retained,int64_t minute,
                           const TerritoryFaction *f,bool initial) {
    (void)f;
    (void)initial;
    return refill_impl(world,c,retained,minute,NULL,0);
}
