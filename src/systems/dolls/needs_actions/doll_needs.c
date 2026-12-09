#include "systems/dolls/doll_life_internal.h"
#include "systems/civilization/world_civ_economy.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <string.h>

void qlcg_life_routine(QlcgDollLifeResident *r) {
    r->task=DOLL_LIFE_ROUTINE;r->resume_task=DOLL_LIFE_ROUTINE;r->reason=DOLL_LIFE_SCHEDULE;
    r->target=DOLL_LIFE_NO_TARGET;r->until_minute=0;r->aid_target=0;
    r->seat_slot=-1;r->nav_count=0;r->nav_index=0;r->walk_arrived=false;
    r->self_meal=0;
}

static bool harvest_crew_paused(const QlcgDollLifeCamp *camp) {
    bool paused=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (r->role!=DOLL_ROLE_GATHER || r->controlled || r->placed || !qlcg_doll_adult(r)) continue;
        if (!r->combat.unconscious && !qlcg_doll_work_blocked(r)) return false;
        paused=true;
    }
    return paused;
}
bool qlcg_life_deliver(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int plot) {
    QlcgDollLifeHarvest *crop=camp->crops+plot;
    if (!crop->pending || harvest_crew_paused(camp) || !qlcg_civ_economy_credit_harvest(w,f,crop->food,crop->wood,crop->fiber)) return false;
    crop->pending=false;
    camp->harvests++;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->controlled && r->task==DOLL_LIFE_HARVEST && r->work_plot==plot) qlcg_life_routine(r);
    }
    return true;
}
bool qlcg_doll_life_offer_harvest(MacroWorld *w,const TerritoryFaction *f,int plot,int day,
                                  int food,int wood,int fiber) {
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    if (!camp || plot<0 || plot>=QLCG_CIV_FARMS || day==INT_MIN || food<0 || wood<0 || fiber<0) return false;
    QlcgDollLifeHarvest *crop=camp->crops+plot;
    if (day<=crop->day) return true;
    if (crop->pending && !qlcg_life_deliver(w,f,camp,plot)) return false;
    if (camp->tier==DOLL_LIFE_DORMANT && !harvest_crew_paused(camp)) {
        if (!qlcg_civ_economy_credit_harvest(w,f,food,wood,fiber)) return false;
        *crop=(QlcgDollLifeHarvest){.day=day};
        camp->harvests++;
        camp->revision++;
        return true;
    }
    *crop=(QlcgDollLifeHarvest){day,qlcg_clampi(food,0,QLCG_CIV_RESOURCE_MAX),
        qlcg_clampi(wood,0,QLCG_CIV_RESOURCE_MAX),qlcg_clampi(fiber,0,QLCG_CIV_RESOURCE_MAX),true};
    camp->revision++;
    return true;
}

uint16_t qlcg_life_add_need(int value,int delta) {
    return (uint16_t)qlcg_clampi(value+delta,0,QLCG_LIFE_NEED_MAX);
}

int qlcg_life_need_rate(double gain) {return (int)lround(gain*NEED_RATE_UNIT);}

int qlcg_life_need_phase(int64_t minute,int rate) {
    int phase=(int)(minute%NEED_RATE_UNIT);
    if (phase<0) phase+=NEED_RATE_UNIT;
    return phase*rate%NEED_RATE_UNIT;
}

int qlcg_life_need_delta(int64_t minute,int64_t minutes,int rate) {
    int magnitude=abs(rate);
    int change=(int)((qlcg_life_need_phase(minute,magnitude)+minutes*magnitude)/NEED_RATE_UNIT);
    return rate<0?-change:change;
}

int qlcg_life_breakfast_start(const QlcgDollPersonalityProfile *p) {
    return qlcg_clampi(qlcg_doll_personality_wake(p)+15,330,520);
}

static bool dinner_ration(const QlcgDollPersonalityProfile *p) {return p->base.ration_dinner_bias>=0;}

int qlcg_life_snack_start(int bed,bool wild) {
    int start=bed-110;
    return !wild && start<DINNER_END?DINNER_END:start;
}

bool qlcg_life_ration_due(const QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,LifeTime time,bool available) {
    if (!available || r->meal_day==time.day || time.clock<360 || time.clock>=1260 || r->satiety>=960) return false;
    if (r->satiety<=300) return true;
    bool dinner=dinner_ration(p);
    int start=dinner?DINNER_START:LUNCH_START,end=dinner?DINNER_END:LUNCH_END;
    return time.clock>=start && time.clock<end &&
        (r->satiety<=p->base.meal_threshold+160 || time.clock>=start+(dinner?25:45));
}

void qlcg_life_serve_ration(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,int32_t day) {
    r->satiety=QLCG_LIFE_NEED_MAX;
    r->meal_day=day;
    camp->meals++;
    if (camp->active_slots&~(1u<<r->slot)) r->social=qlcg_life_add_need(r->social,120);
}

static unsigned self_meal_slot(const QlcgDollPersonalityProfile *p,int clock,bool reserve_ration,bool wild) {
    int bed=qlcg_doll_personality_bed(p,wild);
    if (p->night_snack_threshold && clock>=qlcg_life_snack_start(bed,wild) && clock<bed-18-p->meal_extra_minutes)
        return DOLL_SELF_SNACK;
    if (wild) return 0;
    int breakfast=qlcg_life_breakfast_start(p);
    if (clock>=breakfast && clock<breakfast+90) return DOLL_SELF_BREAKFAST;
    if (clock>=LUNCH_START && clock<LUNCH_END && (!reserve_ration || dinner_ration(p))) return DOLL_SELF_LUNCH;
    if (clock>=DINNER_START && clock<DINNER_END && (!reserve_ration || !dinner_ration(p))) return DOLL_SELF_DINNER;
    return 0;
}

bool qlcg_doll_eat_item(MacroWorld *w,QlcgDollLifeResident *r,InventoryPosition position) {
    (void)w;
    if (!r || r->durability<=0 || r->satiety>=QLCG_LIFE_NEED_MAX) return false;
    InventoryItem item=inventory_at(&r->inventory,&position);
    uint16_t gain=qlcg_doll_food_satiety(item);
    if (!gain || !inventory_discard(&r->inventory,position)) return false;
    r->satiety=qlcg_life_add_need(r->satiety,gain);
    return true;
}
bool qlcg_doll_auto_eat(MacroWorld *w,QlcgDollLifeResident *r,bool require_flag) {
    if (!r || r->durability<=0 || r->satiety>=QLCG_LIFE_NEED_MAX ||
        (require_flag && !inventory_has_auto_eat(&r->inventory))) return false;
    for (int grid=INV_GRID_POCKET;grid>=INV_GRID_PACK;grid--) {
        int cols,rows;
        inventory_grid_dimensions(&r->inventory,grid,&cols,&rows);
        for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
            InventoryItem item=inventory_grid_item(&r->inventory,grid,x,y);
            if (!qlcg_doll_food_satiety(item)) continue;
            InventoryPosition pos={x,y,grid};
            if (require_flag && !inventory_anchor_auto_eat(&r->inventory,pos)) continue;
            return qlcg_doll_eat_item(w,r,pos);
        }
    }
    for (int slot=INV_SLOT_MAIN_HAND;slot<=INV_SLOT_OFF_HAND;slot++) {
        InventoryPosition pos={0,0,slot};
        if (!qlcg_doll_food_satiety(inventory_equipped(&r->inventory,(InventorySlot)slot))) continue;
        if (require_flag && !inventory_anchor_auto_eat(&r->inventory,pos)) continue;
        return qlcg_doll_eat_item(w,r,pos);
    }
    return false;
}

uint8_t qlcg_life_claim_self_meal(QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,
                               LifeTime time,bool reserve_ration,bool wild) {
    unsigned slot=self_meal_slot(p,time.clock,reserve_ration,wild);
    if (!slot || (r->self_meal_day==time.day && (r->self_meals&slot))) return 0;
    if (slot==DOLL_SELF_SNACK) {
        if (r->satiety>p->night_snack_threshold) return 0;
    } else {
        if (r->satiety>=960) return 0;
        if (r->satiety>p->base.meal_threshold+160 &&
            ((slot==DOLL_SELF_LUNCH && time.clock<LUNCH_START+40) ||
             (slot==DOLL_SELF_DINNER && time.clock<DINNER_START+20))) return 0;
    }
    if (r->self_meal_day!=time.day) {r->self_meal_day=time.day;r->self_meals=0;}
    r->self_meals|=(uint8_t)slot;
    return (uint8_t)slot;
}

int qlcg_life_self_meal_duration(const QlcgDollPersonalityProfile *p,uint8_t slot) {
    return slot==DOLL_SELF_SNACK?14+p->meal_extra_minutes:8+(3*p->meal_extra_minutes+2)/5;
}

bool qlcg_life_eat_carried_meal(QlcgDollLifeResident *r,uint8_t slot) {
    if (!inventory_has_items(&r->inventory) || !qlcg_doll_auto_eat(NULL,r,false)) return false;
    r->social=qlcg_life_add_need(r->social,slot==DOLL_SELF_SNACK?55:25);
    return true;
}

void qlcg_life_eat_home_meal(QlcgDollLifeResident *r,uint8_t slot) {
    bool snack=slot==DOLL_SELF_SNACK;
    r->satiety=snack?QLCG_LIFE_NEED_MAX:qlcg_life_add_need(r->satiety,340);
    r->social=qlcg_life_add_need(r->social,snack?55:25);
}

bool qlcg_life_assigned_home(const QlcgDollLifeResident *r) {
    return r->home_bound || r->home<QLCG_SETTLEMENT_PARTS;
}

void qlcg_life_coarse_self_meal(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,
                             LifeTime time,bool ration) {
    uint8_t slot=qlcg_life_claim_self_meal(r,p,time,ration,false);
    if (slot && !qlcg_life_eat_carried_meal(r,slot) && !r->placed && !(qlcg_doll_away(camp)&(1u<<r->slot)) && qlcg_life_assigned_home(r))
        qlcg_life_eat_home_meal(r,slot);
}
