#include "doll_social.h"
#include "doll_affordance.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <math.h>

enum { SOCIAL_REACH = 3, PROVOCATION_REACH = 2, SOCIAL_CHECK_MINUTES = 15, SOCIAL_NEARBY_LIMIT = 16 };

Inventory *qlcg_doll_social_inventory(MacroWorld *home,QlcgDollLifeResident *r) {
    return r->controlled && home->active_host_inventory?home->active_host_inventory:&r->inventory;
}

unsigned qlcg_doll_food_supplies(const Inventory *inv,InventoryPosition *first) {
    unsigned food=0;
    for (int grid=INV_GRID_POCKET;grid>=INV_GRID_PACK;grid--) {
        int cols,rows;
        inventory_grid_dimensions(inv,grid,&cols,&rows);
        for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
            InventoryPosition pos={x,y,grid};
            InventoryItem item=inventory_grid_item(inv,grid,x,y);
            if (!qlcg_doll_food_satiety(item)) continue;
            if (!food && first) *first=pos;
            food+=inventory_quantity(inv,pos);
            if (food>=2) return 2;
        }
    }
    for (int slot=INV_SLOT_MAIN_HAND;slot<=INV_SLOT_OFF_HAND;slot++) {
        if (!qlcg_doll_food_satiety(inventory_equipped(inv,(InventorySlot)slot))) continue;
        InventoryPosition pos={0,0,slot};
        if (!food && first) *first=pos;
        food+=inventory_quantity(inv,pos);
        if (food>=2) return 2;
    }
    return food;
}

bool qlcg_doll_social_take_turn(QlcgDollLifeResident *r,int32_t day) {
    if (r->reputation.attempted && day<=r->reputation.attempt_day) return false;
    r->reputation.attempted=true;
    r->reputation.attempt_day=day;
    return true;
}

static int score_with_personality(QlcgDollDeed deed,const QlcgDollLifeResident *r,
                                  const QlcgDollLifeResident *target,QlcgDollLevels known,const uint8_t *personality) {
    int impulse=personality[0],caution=9-personality[2],adventure=personality[3],social=personality[5];
    switch (deed) {
        case DOLL_SHARE_FOOD:
            return 36+3*social+(DOLL_SOCIAL_HUNGRY-target->satiety)/16+4*known.fame;
        case DOLL_AID_PERSON:
            return 33+3*social+(DOLL_SOCIAL_HUNGRY-target->will)/15+4*known.fame;
        case DOLL_STEAL_FOOD:
            return 31+3*impulse+(350-r->satiety)/10-2*social;
        case DOLL_PROVOKE:
            return 10+2*impulse+3*adventure-caution+(720-r->will)/22+(adventure-caution)*known.infamy/2;
        default:
            return 0;
    }
}

int qlcg_doll_social_score(QlcgDollDeed deed,const QlcgDollLifeResident *r,
                           const QlcgDollLifeResident *target,QlcgDollLevels known) {
    uint8_t personality[DOLL_TEMPORAL_COUNT];
    if (!qlcg_doll_temporal_unpack(qlcg_doll_resident_personality(r).temporal,personality)) return 0;
    return score_with_personality(deed,r,target,known,personality);
}

typedef struct {
    MacroWorld *home;
    QlcgDollLifeResident *resident;
    int faction,score;
    QlcgDollDeed deed;
    InventoryPosition source;
} SocialChoice;

typedef struct {
    MacroWorld *place,*home;
    QlcgDollLifeResident *actor;
    QlcgDollRef ref;
    int faction;
    int32_t day;
    float x,z;
    unsigned food;
    bool food_checked;
    uint8_t personality[DOLL_TEMPORAL_COUNT];
    InventoryPosition food_source;
    SocialChoice choice;
} SocialEncounter;

static bool position(const MacroWorld *place,const MacroWorld *home,int faction,
                     const QlcgDollLifeResident *r,float *x,float *z) {
    if (r->indoor || r->needs_placement || r->cave_feet || r->cave_mode) return false;
    if (r->placed) {
        if (r->plane_x!=place->opt.plane_x || r->plane_z!=place->opt.plane_z) return false;
        *x=r->wx;*z=r->wz;
    } else {
        if (home!=place || faction<0) return false;
        *x=home->factions[faction].wx+r->x;*z=home->factions[faction].wz+r->z;
    }
    return isfinite(*x) && isfinite(*z);
}

static void score_candidate(SocialEncounter *enc,MacroWorld *home,int faction,QlcgDollLifeResident *target) {
    float x,z;
    if (!target || target==enc->actor || target->durability<=0 || target->combat.unconscious ||
        !position(enc->place,home,faction,target,&x,&z)) return;
    float dx=qlcg_camp_wrap_dx(enc->place,x-enc->x),dz=z-enc->z;
    float distance=dx*dx+dz*dz;
    if (distance>SOCIAL_REACH*SOCIAL_REACH) return;
    const QlcgDollLifeResident *r=enc->actor;
    bool can_share=r->satiety>=650 && target->satiety<=DOLL_SOCIAL_HUNGRY;
    bool steal=r->satiety<=350;
    bool can_aid=r->role!=DOLL_ROLE_PRIEST && r->will>=630 && target->will<=DOLL_SOCIAL_HUNGRY;
    bool can_provoke=r->will<=720 && distance<=PROVOCATION_REACH*PROVOCATION_REACH &&
        !target->battle_opponent.id && !target->combat.quiet && target->task!=DOLL_LIFE_REST && qlcg_doll_adult(target);
    if (!can_share && !steal && !can_aid && !can_provoke) return;
    bool at_war=(can_share || can_aid || can_provoke) &&
        qlcg_doll_reputation_at_war(enc->place,enc->home,enc->faction,home,faction);
    bool share=!at_war && can_share;
    bool aid=!at_war && can_aid;
    bool provoke=!at_war && can_provoke;
    if (!share && !steal && !aid && !provoke) return;
    if ((share || steal) && !enc->food_checked) {
        enc->food=qlcg_doll_food_supplies(&r->inventory,&enc->food_source);
        enc->food_checked=true;
    }
    InventoryPosition stolen={0};
    bool available[DOLL_DEED_COUNT]={
        share && enc->food>=2,
        steal && !enc->food && qlcg_doll_food_supplies(qlcg_doll_social_inventory(home,target),&stolen),
        aid,
        provoke
    };
    if (!available[0] && !available[1] && !available[2] && !available[3]) return;
    QlcgDollRef ref=qlcg_doll_ref(home,faction,target->id);
    QlcgDollLevels known=qlcg_doll_reputation_visible(enc->ref,ref,target,false)?qlcg_doll_levels(target):(QlcgDollLevels){0};
    uint32_t seed=r->id^qlcg_hash_u32(target->id)^qlcg_hash_u32((uint32_t)enc->day);
    for (unsigned i=0;i<DOLL_DEED_COUNT;i++) {
        if (!available[i]) continue;
        int roll=(int)(qlcg_hash_u32(seed^(i+1)*0x9e3779b9u)%100u);
        int score=score_with_personality((QlcgDollDeed)i,r,target,known,enc->personality)-roll;
        if (score<=enc->choice.score) continue;
        enc->choice=(SocialChoice){home,target,faction,score,(QlcgDollDeed)i,i==DOLL_STEAL_FOOD?stolen:enc->food_source};
    }
}

static void score_ref(SocialEncounter *enc,QlcgDollRef ref) {
    MacroWorld *home;
    int faction;
    if (!ref.id) return;
    QlcgDollLifeResident *target=qlcg_doll_resolve(enc->place,ref,&home,&faction);
    if (target) score_candidate(enc,home,faction,target);
}

static void perform(SocialEncounter *enc,int64_t minute) {
    const SocialChoice *choice=&enc->choice;
    QlcgDollLifeResident *r=enc->actor,*target=choice->resident;
    if (!target || !qlcg_doll_social_take_turn(r,enc->day)) return;
    if (choice->deed==DOLL_PROVOKE) {
        uint32_t roll=qlcg_hash_u32(r->id^target->id^(uint32_t)minute);
        int power=qlcg_doll_attack_power(INV_ITEM_NONE);
        qlcg_doll_apply_strike(enc->home,enc->faction,r,choice->home,choice->faction,target,
                             DOLL_HIT_TORSO,INV_ITEM_NONE,power,roll,minute);
        return;
    }
    if (choice->deed==DOLL_AID_PERSON) {
        target->will=(uint16_t)qlcg_clampi(target->will+120,0,QLCG_LIFE_NEED_MAX);
        target->will_shock=(uint16_t)qlcg_clampi(target->will_shock-120,0,QLCG_LIFE_NEED_MAX);
    } else {
        Inventory *actor_bag=&r->inventory,*other_bag=qlcg_doll_social_inventory(choice->home,target);
        bool steal=choice->deed==DOLL_STEAL_FOOD;
        if (!inventory_transfer_one(steal?other_bag:actor_bag,choice->source,steal?actor_bag:other_bag)) return;
        if (other_bag!=&target->inventory) target->inventory=*other_bag;
    }
    qlcg_doll_reputation_award(enc->home,enc->faction,r,choice->home,target,choice->deed,minute);
}

void qlcg_doll_social_step(MacroWorld *place,MacroWorld *home,int faction,QlcgDollLifeResident *r,
    const QlcgDollRef *nearby,size_t count,int64_t minute,double deadline) {
    if (r->controlled || r->durability<=0 || !qlcg_doll_adult(r) || r->combat.unconscious || r->combat.quiet ||
        r->battle_opponent.id || r->following_player || r->enclosure_target.id || r->prayer.place ||
        r->physiology_rest || r->energy<220 || r->task!=DOLL_LIFE_ROUTINE || qlcg_doll_work_blocked(r)) return;
    int32_t day=qlcg_doll_game_day(minute);
    if (r->reputation.attempted && day<=r->reputation.attempt_day) return;
    int64_t rem=minute%SOCIAL_CHECK_MINUTES;
    int64_t check=minute-rem-(rem<0?SOCIAL_CHECK_MINUTES:0)+1;
    if (r->social_check_minute==check || qlcg_now_ms()>=deadline) return;
    SocialEncounter enc={.place=place,.home=home,.actor=r,.ref=qlcg_doll_ref(home,faction,r->id),
                         .faction=faction,.day=day};
    if (!position(place,home,faction,r,&enc.x,&enc.z)) return;
    r->social_check_minute=check;
    if (!qlcg_doll_temporal_unpack(qlcg_doll_resident_personality(r).temporal,enc.personality)) return;
    score_ref(&enc,place->active_host);
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,faction);
    if (camp) {
        for (uint32_t slots=camp->active_slots;slots;slots&=slots-1)
            score_candidate(&enc,home,faction,(QlcgDollLifeResident *)(camp->residents+qlcg_ctz32(slots)));
    }
    size_t start=count?qlcg_hash_u32(r->id^(uint32_t)check)%count:0;
    for (size_t i=0;i<count && i<SOCIAL_NEARBY_LIMIT;i++)
        score_ref(&enc,nearby[(start+i)%count]);
    perform(&enc,minute);
}
