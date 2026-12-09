#include "doll_life_internal.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include <math.h>

const MacroWorld *qlcg_life_encounter_position(const MacroWorld *home,int faction,const QlcgDollLifeResident *r,
                                               float *x,float *z) {
    if (r->indoor && !r->cave_feet) return NULL;
    if (r->placed || faction<0) {
        *x=r->wx;*z=r->wz;
        return qlcg_infinite_find(home,r->plane_x,r->plane_z);
    }
    *x=home->factions[faction].wx+r->x;
    *z=home->factions[faction].wz+r->z;
    return home;
}

bool qlcg_doll_battle_goal(const MacroWorld *w,const QlcgDollLifeResident *r,float *x,float *z) {
    MacroWorld *home;
    int faction;
    const QlcgDollLifeResident *peer=qlcg_doll_resolve(w,r->battle_opponent,&home,&faction);
    return peer && peer->durability>0 && qlcg_life_encounter_position(home,faction,peer,x,z)==w;
}

bool qlcg_doll_battle_begin(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,double unix_ms) {
    int64_t minute;
    if (qlcg_doll_ref_equal(&a,&b) || !qlcg_life_clock_minute(unix_ms,&minute)) return false;
    MacroWorld *home[2];
    int faction[2];
    QlcgDollLifeResident *first=qlcg_doll_resolve(w,a,home,faction);
    QlcgDollLifeResident *second=qlcg_doll_resolve(w,b,home+1,faction+1);
    if (!first || !second || first->durability<=0 || second->durability<=0 ||
        first->battle_opponent.id || second->battle_opponent.id) return false;
    float x,z,xx,zz;
    const MacroWorld *place=qlcg_life_encounter_position(home[0],faction[0],first,&x,&z);
    if (!place || qlcg_life_encounter_position(home[1],faction[1],second,&xx,&zz)!=place ||
        !qlcg_dist_within(qlcg_camp_wrap_dx(place,x-xx),z-zz,128.f,true)) return false;
    first->battle_opponent=b;second->battle_opponent=a;
    first->battle_next_minute=second->battle_next_minute=minute+1;
    return true;
}

static InventoryItem encounter_weapon(const QlcgDollLifeResident *r) {
    return inventory_equipment_works(&r->inventory,INV_SLOT_MAIN_HAND)?
        inventory_equipped(&r->inventory,INV_SLOT_MAIN_HAND):INV_ITEM_NONE;
}

static int encounter_power(const QlcgDollLifeResident *r,InventoryItem weapon) {
    if (r->combat.unconscious || r->controlled || r->durability<=0) return 0;
    int base=weapon?qlcg_doll_attack_power(weapon):DOLL_HIT_MIN/10;
    return (int)lroundf(base*qlcg_doll_trait_strength(r->id)*qlcg_doll_hand_strength(&r->combat,false));
}

void qlcg_life_tier_encounter(MacroWorld *root,QlcgDollRef ref,QlcgDollLifeResident *r,int64_t minute) {
    if (r->battle_next_minute>minute) return;
    MacroWorld *home,*other;
    int faction,other_faction;
    QlcgDollLifeResident *peer=qlcg_doll_resolve(root,r->battle_opponent,&other,&other_faction);
    if (!peer || !qlcg_doll_ref_equal(&ref,&peer->battle_opponent) || r->durability<=0 || peer->durability<=0) {
        r->battle_opponent=(QlcgDollRef){0};
        return;
    }
    if (qlcg_doll_resolve(root,ref,&home,&faction)!=r) return;
    float x,z,xx,zz;
    const MacroWorld *place=qlcg_life_encounter_position(home,faction,r,&x,&z);
    if (!place || qlcg_life_encounter_position(other,other_faction,peer,&xx,&zz)!=place) return;
    float distance=hypotf(qlcg_camp_wrap_dx(place,x-xx),z-zz);
    if (distance>160.f) {
        r->battle_opponent=peer->battle_opponent=(QlcgDollRef){0};
        return;
    }
    bool on_screen=r->tier_ready && peer->tier_ready &&
        r->movement_tier<=DOLL_TIER_T2 && peer->movement_tier<=DOLL_TIER_T2;
    if ((r->controlled || peer->controlled) && !on_screen) return;
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(home,faction>=0?home->factions+faction:NULL);
    QlcgDollLifeCamp *peer_camp=qlcg_life_camp_mutable(other,other_faction>=0?other->factions+other_faction:NULL);
    TerritoryFaction *f=camp?home->factions+faction:NULL,*g=peer_camp?other->factions+other_faction:NULL;
    InventoryItem a=encounter_weapon(r),b=encounter_weapon(peer);
    int delay_a=qlcg_clampi((qlcg_doll_attack_cooldown(a)+999)/1000,1,10);
    int delay_b=qlcg_clampi((qlcg_doll_attack_cooldown(b)+999)/1000,1,10);
    int delay=delay_a>delay_b?delay_a:delay_b;
    LifeTemperature temperature={0};
    while (r->battle_next_minute<=minute) {
        int64_t event=r->battle_next_minute;
        if (event<r->last_sim_minute) event=r->last_sim_minute;
        if (event<peer->last_sim_minute) event=peer->last_sim_minute;
        if (event>minute) return;
        r->battle_next_minute=peer->battle_next_minute=event+delay;
        if (!qlcg_life_tier_advance_person(home,f,camp,r,event,&home->independent,&temperature,false) ||
            !qlcg_life_tier_advance_person(other,g,peer_camp,peer,event,&other->independent,&temperature,false)) break;
        int p=encounter_power(r,a),q=encounter_power(peer,b);
        if (on_screen && distance>fmaxf(1.15f,qlcg_doll_attack_reach(a))) p=0;
        if (on_screen && distance>fmaxf(1.15f,qlcg_doll_attack_reach(b))) q=0;
        if (!p && !q) return;
        uint32_t roll=qlcg_hash_u32(r->id^peer->id^qlcg_hash_u32((uint32_t)event));
        int damage=0;
        if (p) damage+=qlcg_doll_combat_hit_ex(peer,DOLL_HIT_TORSO,p,qlcg_doll_damage_type(a),
            qlcg_doll_armor_pen(a),(DollQuality)other->opt.doll_quality,roll^peer->id);
        if (q) damage+=qlcg_doll_combat_hit_ex(r,DOLL_HIT_TORSO,q,qlcg_doll_damage_type(b),
            qlcg_doll_armor_pen(b),(DollQuality)home->opt.doll_quality,roll^r->id);
        if (damage && f && g && camp && peer_camp &&
            ((camp->army_members&(1u<<r->slot)) || (peer_camp->army_members&(1u<<peer->slot))))
            qlcg_governance_contact(home,f,other,g,qlcg_doll_game_day(event),3);
        if (r->durability<=0 || peer->durability<=0) break;
    }
    if (r->durability<=0 || peer->durability<=0) r->battle_opponent=peer->battle_opponent=(QlcgDollRef){0};
}

void qlcg_doll_battle_advance(MacroWorld *w,QlcgDollRef fighter,int64_t minute) {
    QlcgDollLifeResident *resident=qlcg_doll_resolve(w,fighter,NULL,NULL);
    if (resident && resident->battle_opponent.id) qlcg_life_tier_encounter(w,fighter,resident,minute);
}

static bool distant_tea_body(const QlcgDollLifeResident *r) {
    return r && r->sim_ready && (!r->tier_ready || r->sim_tier>=DOLL_TIER_T6) &&
        !r->controlled && !r->placed && r->durability>0;
}

uint32_t qlcg_life_tier_tea_boundary(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                   uint32_t mask,int64_t *end) {
    uint32_t scheduled=0;
    uint32_t eligible=camp->active_slots&~qlcg_doll_away(camp);
    for (uint32_t slots=eligible;slots;slots&=slots-1) { unsigned i=qlcg_ctz32(slots);
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->partner_id || r->id>=r->partner_id || !distant_tea_body(r)) continue;
        QlcgDollLifeResident *mate=qlcg_life_resident_at(camp,r->partner_id);
        if (!distant_tea_body(mate) || mate->partner_id!=r->id) continue;
        uint32_t pair=(1u<<i)|(1u<<mate->slot);
        if (!(pair&mask) || (pair&eligible)!=pair) continue;
        int64_t after=r->last_sim_minute>mate->last_sim_minute?r->last_sim_minute:mate->last_sim_minute;
        if (after>=*end) continue;
        LifeTime time=qlcg_life_time(w,f,after);
        int64_t tea=after+840-time.clock+(time.clock>=840?LIFE_DAY_MINUTES:0);
        if (tea>*end) continue;
        if (tea<*end) {scheduled=0;*end=tea;}
        scheduled|=pair;
    }
    return scheduled;
}

void qlcg_life_tier_finish_tea(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,uint32_t scheduled,LifeTime time) {
    for (uint32_t slots=scheduled&camp->active_slots;slots;slots&=slots-1) { unsigned i=qlcg_ctz32(slots);
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->partner_id || r->id>=r->partner_id || r->id==camp->guard_owner || !qlcg_life_tea_possible(r,time)) continue;
        QlcgDollLifeResident *mate=qlcg_life_resident_at(camp,r->partner_id);
        if (!qlcg_life_tea_possible(mate,time) || !(scheduled&(1u<<mate->slot)) || mate->id==camp->guard_owner ||
            r->last_sim_minute!=time.minute || mate->last_sim_minute!=time.minute ||
            (r->social>qlcg_doll_resident_profile(r)->base.tea_threshold &&
             mate->social>qlcg_doll_resident_profile(mate)->base.tea_threshold)) continue;
        qlcg_life_finish_tea(w,camp,f,r,mate,time);
    }
}
