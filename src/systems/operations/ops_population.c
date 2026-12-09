#include "ops_population.h"
#include "ops_hooks.h"
#include "systems/dolls/doll_population.h"
#include "core/math_util.h"
#include "systems/civilization/world_civ_economy.h"
#include <string.h>

static bool same_group(QlcgDollPopulationBucket a,QlcgDollPopulationBucket b) {
    return a.age==b.age && a.job==b.job && a.pregnant==b.pregnant && a.health==b.health;
}

static void add_group(QlcgDollLifeCamp *camp,QlcgDollPopulationBucket bucket) {
    if (!bucket.count) return;
    for (unsigned i=0;i<camp->bucket_count;i++) if (same_group(camp->buckets[i],bucket)) {
        camp->buckets[i].count+=bucket.count;
        return;
    }
    camp->buckets[camp->bucket_count++]=bucket;
}

static void remove_empty(QlcgDollLifeCamp *camp,unsigned index) {
    if (camp->buckets[index].count) return;
    unsigned count=--camp->bucket_count;
    memmove(camp->buckets+index,camp->buckets+index+1,(count-index)*sizeof(camp->buckets[0]));
}

void qlcg_doll_buckets_jobs(QlcgDollLifeCamp *camp,uint8_t remaining[DOLL_SETTLEMENT_JOBS]) {
    for (unsigned i=0;i<camp->bucket_count;) {
        QlcgDollPopulationBucket *bucket=camp->buckets+i;
        if (bucket->count>remaining[bucket->job]) bucket->count=remaining[bucket->job];
        remaining[bucket->job]-=bucket->count;
        if (bucket->count) i++;
        else remove_empty(camp,i);
    }
}

bool qlcg_doll_bucket_add(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                          QlcgDollLifeResident *r,int32_t day,uint32_t heir) {
    qlcg_ops_register_hooks();
    if (r->slot>=QLCG_LIFE_RESIDENTS) return false;
    uint32_t bit=1u<<r->slot;
    if ((w->districts && f->level) || f->additional_residents || r->id==heir || r->durability<=0 ||
        r->gestation_minutes || r->will_shock || r->altar_minutes || r->task==DOLL_LIFE_RECOVER ||
        r->combat.struck || r->combat.quiet || r->combat.bleeding || r->combat.unconscious ||
        (qlcg_doll_away(camp)&bit) || r->id==camp->guard_owner ||
        r->id==camp->chair_owner || camp->bucket_count>=QLCG_LIFE_RESIDENTS ||
        qlcg_doll_life_identity_retained(w,f,r)) return false;

    const QlcgDollLifeResident *partner=qlcg_doll_life_find(w,f,r->partner_id);
    if (partner && qlcg_doll_named(partner) && (r->closeness || partner->closeness)) return false;
    int job=qlcg_doll_job(r->role);
    if (job<0 || !(camp->active_slots&bit)) return false;
    if (inventory_has_items(&r->inventory) && !qlcg_civ_warehouse_reclaim_inventory(w,f,&r->inventory)) return false;
    if (!camp->bucket_count) camp->bucket_day=day;
    unsigned age=qlcg_doll_age_band(r->age_days);
    int health=qlcg_clampi((int)(DOLL_HEALTH_BANDS*r->durability/r->max_days),0,DOLL_HEALTH_BANDS-1);
    add_group(camp,(QlcgDollPopulationBucket){(uint8_t)age,(uint8_t)job,0,(uint8_t)health,1});
    camp->active_slots&=~bit;
    *r=(QlcgDollLifeResident){0};
    camp->revision++;
    qlcg_doll_repair_links(camp);
    return true;
}

void qlcg_doll_buckets_expand(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t minute) {
    qlcg_ops_register_hooks();
    if (!camp->bucket_count) return;
    QlcgDollCamp layout;
    qlcg_doll_prepare_camp(w,f,&layout);
    int offset=qlcg_world_flat(w)?0:qlcg_timezone_offset_min(f->wx,w->circumference);
    uint32_t seed=qlcg_hash_str(f->uid)^qlcg_hash_u32((uint32_t)minute);
    for (uint32_t slots=~(camp->active_slots|camp->reclaim_slots);slots && camp->bucket_count;slots&=slots-1) {
        int i=(int)qlcg_ctz32(slots);
        uint32_t bit=1u<<i;
        unsigned group=qlcg_hash_u32(++seed)%camp->bucket_count;
        QlcgDollPopulationBucket *bucket=camp->buckets+group;
        QlcgDollLifeResident r={.slot=(uint8_t)i,.meal_day=INT32_MIN,.tea_day=INT32_MIN,
            .last_contact_day=INT32_MIN,.last_sim_minute=minute,.sim_ready=true,
            .will=1000,.satiety=625,.energy=680,.social=550,.temperature=37,.seat_slot=-1,.home_slot=-1};
        if (!qlcg_doll_refill_bucket(camp,&r,bucket,seed^++f->generations)) continue;
        QlcgDollSample pose;
        if (qlcg_doll_sample_resident(&layout,i,r.role,r.id,minute*60000.,offset,&pose)) {
            r.x=pose.x;r.z=pose.z;r.yaw=pose.yaw;r.indoor=pose.indoor;r.routine_state=(uint8_t)pose.state;r.routine_motion=pose.motion;
        }
        r.pending_visibility=true;r.needs_placement=true;
        camp->residents[i]=r;camp->active_slots|=bit;
        bucket->count--;remove_empty(camp,group);
        camp->revision++;
    }
    qlcg_doll_repair_links(camp);
}

static unsigned cohort_roll(unsigned count,double probability,uint32_t *seed) {
    unsigned hits=0;
    for (unsigned i=0;i<count;i++) if (qlcg_rand01(seed)<probability) hits++;
    return hits;
}

void qlcg_doll_buckets_day(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int32_t day) {
    qlcg_ops_register_hooks();
    if (!camp->bucket_count || camp->bucket_day>=day) return;
    bool changed=false;
    uint32_t faction_seed=qlcg_hash_str(f->uid);
    while (camp->bucket_count && camp->bucket_day<day) {
        QlcgDollPopulationBucket prior[QLCG_LIFE_RESIDENTS];
        unsigned groups=camp->bucket_count;
        memcpy(prior,camp->buckets,groups*sizeof(*prior));
        camp->bucket_count=0;
        uint32_t seed=faction_seed^qlcg_hash_u32((uint32_t)++camp->bucket_day);
        bool fed=qlcg_civ_economy_ration(w,f,camp->bucket_day-1);
        for (unsigned i=0;i<groups;i++) {
            QlcgDollPopulationBucket b=prior[i];
            unsigned wear=cohort_roll(b.count,(fed?1.0:1.2)/(20000.0/DOLL_HEALTH_BANDS),&seed);
            if (wear && b.health) {
                QlcgDollPopulationBucket worn=b;
                worn.health--;worn.count=(uint8_t)wear;
                add_group(camp,worn);
            } else if (wear) {
                f->occupations[b.job]-=(uint8_t)wear;
                changed=true;
            }
            b.count-=(uint8_t)wear;
            if (b.age+1<DOLL_AGE_BANDS) {
                unsigned grown=cohort_roll(b.count,1./qlcg_doll_age_band_days(b.age),&seed);
                QlcgDollPopulationBucket older=b;
                older.age++;older.count=(uint8_t)grown;
                add_group(camp,older);
                b.count-=(uint8_t)grown;
            }
            add_group(camp,b);
        }
    }
    if (changed) {camp->revision++;qlcg_civ_population_changed(w,f);}
}

bool qlcg_doll_bucket_starve(MacroWorld *w,TerritoryFaction *f) {
    QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp(w,f);
    if (!camp || !camp->bucket_count) return false;
    unsigned index=0;
    for (unsigned i=1;i<camp->bucket_count;i++) if (camp->buckets[i].health<camp->buckets[index].health) index=i;
    QlcgDollPopulationBucket *b=camp->buckets+index;
    f->occupations[b->job]--;b->count--;
    remove_empty(camp,index);
    camp->revision++;
    qlcg_civ_population_changed(w,f);
    return true;
}
