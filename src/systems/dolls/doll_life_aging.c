#include "doll_life_internal.h"
#include "doll_family.h"
#include "doll_ops_hooks.h"


#include "doll_social.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/world_polity.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_chronicle.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/climate/climate_season.h"
#include "systems/civilization/world_culture.h"
#include "systems/calendar/calendar.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void qlcg_doll_life_jump(MacroWorld *w,double unix_ms) {
    int64_t minute;
    bool was_jumping=w && w->doll_life && w->doll_life->jumping;
    if (w && w->doll_life) w->doll_life->jumping=true;
    qlcg_doll_life_clock(w,unix_ms);
    if (w && w->doll_life) w->doll_life->jumping=was_jumping;
    if (!w || !w->doll_life || !qlcg_life_clock_minute(unix_ms,&minute)) return;
    for (int i=0;i<MAX_FACTIONS;i++) {
        QlcgDollLifeCamp *camp=w->doll_life->camp[i];
        if (!camp || minute<=camp->last_minute) continue;
        int64_t elapsed=minute-camp->last_minute;
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->residents[j].task!=DOLL_LIFE_ROUTINE)
            camp->residents[j].until_minute+=elapsed;
        camp->last_minute=minute;
        camp->last_move_ms=unix_ms;
        camp->revision++;
    }
}

static void finish_gestation(QlcgDollLifeResident *r) {
    r->gestation_minutes=0;
    r->gestation_parent=(QlcgDollFamilyRef){0};
}

static void check_miscarriage(QlcgDollLifeResident *r,int64_t minute) {
    if (!r->gestation_minutes || !qlcg_doll_in_danger(r)) return;
    int left=r->gestation_minutes>0?r->gestation_minutes:0;
    double elapsed=(QLCG_DOLL_GESTATION_MINUTES-left)/(double)LIFE_DAY_MINUTES;
    uint64_t tick=(uint64_t)minute;
    uint32_t draw=qlcg_hash_u32(r->id^qlcg_hash_u32((uint32_t)tick)^qlcg_hash_u32((uint32_t)(tick>>32)));
    r->miscarriage_loss=elapsed*(.8+.2*draw/(double)UINT32_MAX);
    r->durability=fmax(0,r->durability-r->miscarriage_loss);
    r->miscarried=true;
    finish_gestation(r);
}

static bool at_friendly_altar(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    float x,z;
    return f && w->lots && qlcg_life_local_position(w,f,r,&x,&z) && qlcg_lot_on_altar(w,f,x,z);
}
typedef struct { float ambient; bool sheltered,outside; int offset; } BodyTemperature;

static double body_wear_rate(const QlcgDollLifeResident *r,DollQuality quality) {
    float stress=fmaxf(35.5f-r->temperature,r->temperature-38.5f);
    float thermal=stress>0?fminf(stress*.08f,.35f)/qlcg_doll_trait_vitality(r->id):0;
    return (1+qlcg_doll_wear(r)*.01+thermal)/LIFE_DAY_MINUTES+qlcg_doll_bleed_rate_for(r,quality);
}

static bool will_under_stress(const QlcgDollLifeResident *r) {
    return r->will_shock>0 || qlcg_doll_in_danger(r) || r->temperature<35.5f || r->temperature>38.5f ||
        r->combat.bleeding>0 || (r->combat.capacity && r->combat.spent*2>=r->combat.capacity);
}

static int64_t elapsed_ticks(int64_t start,int64_t elapsed,int interval) {
    int64_t phase=start%interval;
    if (phase<0) phase+=interval;
    return (phase+elapsed)/interval;
}

static bool changing_thermal_wear(float now,float target) {
    return fabsf(now-target)>.001f &&
        (fminf(now,target)<35.5f || fmaxf(now,target)>38.5f);
}

static float approach_temperature(float now,float target,int64_t minutes) {
    if (fabsf(now-target)<=.001f) return target;
    float next=target+(now-target)*(float)exp(-minutes/60.0);
    return fabsf(next-target)<=.001f?target:next;
}

typedef struct {
    bool managed,rest,ration,visible_meals;
    QlcgDollLifeCamp *camp;
    LifeTime time;
} LifeNeeds;
typedef struct { int satiety,energy,recovery,social; } NeedRates;

static int64_t limit_need_step(int64_t minute,int64_t step,int rate,int amount) {
    if (amount<=0) return step;
    int span=(amount*NEED_RATE_UNIT-qlcg_life_need_phase(minute,rate)+rate-1)/rate;
    return span<step?span:step;
}

static int64_t needs_span(const QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,int64_t minute,
                          int64_t step,NeedRates rate,LifeNeeds needs,bool has_food,bool auto_food) {
    if (r->satiety)
        step=limit_need_step(minute,step,rate.satiety,r->satiety>300?r->satiety-300:1);
    if (r->physiology_rest) step=limit_need_step(minute,step,rate.recovery,p->base.wake_threshold-r->energy);
    else if (!needs.rest) step=limit_need_step(minute,step,rate.energy,r->energy-p->base.rest_threshold);
    int threshold=auto_food?p->base.meal_threshold:has_food?350:-1;
    if (threshold>=0) {
        if (r->satiety<=threshold) return 1;
        step=limit_need_step(minute,step,rate.satiety,r->satiety-threshold);
    }
    if (needs.ration && !needs.visible_meals && r->satiety<=300 && r->meal_day!=needs.time.day) {
        int clock=needs.time.clock+(int)(minute-needs.time.minute);
        if (clock<360 && step>360-clock) step=360-clock;
        else if (clock>=360 && clock<1260) step=1;
    }
    if (r->social) {
        bool variable_wear=r->social<=300 || (r->will==QLCG_LIFE_NEED_MAX && r->social>=700 && r->satiety>300);
        step=limit_need_step(minute,step,rate.social,variable_wear?1:r->social-300);
    }
    return step;
}

static int64_t limit_will_need(int64_t minute,int64_t step,int64_t phase,int rate,int amount) {
    if (amount<=0 || rate<=0) return step;
    int64_t span=limit_need_step(minute,step,rate,amount);
    if (span>=step) return step;
    int64_t aligned=((phase+span+14)/15)*15-phase;
    return aligned<step?aligned:step;
}

static void coarse_meal(QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,LifeNeeds needs) {
    if (needs.visible_meals || r->combat.unconscious || r->physiology_rest ||
        r->following_player || r->battle_opponent.id) return;
    if (r->task==DOLL_LIFE_MEAL && r->self_meal) {
        if (needs.time.minute<r->until_minute) return;
        if (!needs.rest && r->target==DOLL_LIFE_HOME && !r->placed && qlcg_life_assigned_home(r)) qlcg_life_eat_home_meal(r,r->self_meal);
        qlcg_life_routine(r);
    }
    if (needs.rest) return;
    int clock=needs.time.clock;
    if (clock==LUNCH_START+45 || clock==DINNER_START+25) {
        if (qlcg_life_ration_due(r,p,needs.time,needs.ration)) qlcg_life_serve_ration(needs.camp,r,needs.time.day);
        else qlcg_life_coarse_self_meal(needs.camp,r,p,needs.time,needs.ration);
    } else if (clock==qlcg_life_breakfast_start(p) || clock==qlcg_life_snack_start(qlcg_doll_personality_bed(p,false),false)) {
        qlcg_life_coarse_self_meal(needs.camp,r,p,needs.time,needs.ration);
    }
}

static double advance_body_segment(QlcgDollLifeResident *r,int64_t from,int64_t minutes,BodyTemperature temperature,
                           bool travelling,bool altar,DollQuality quality,LifeNeeds needs) {
    check_miscarriage(r,from);
    if (r->durability<=0) return 0;
    if (!minutes) return -1;
    float ambient=temperature.ambient;
    if (ambient<20.f) {
        float warmth=qlcg_doll_clothing_warmth(&r->inventory);
        if (warmth>0) ambient=fminf(20.f,ambient+warmth);
    }
    float target=37+.1f*(ambient-20)*(r->indoor || temperature.sheltered?.5f:1.f);
    bool adapting=!needs.managed && (r->controlled || (r->placed && !travelling));
    bool wild=adapting && !r->controlled;
    bool activity=adapting && r->active_motion;
    bool company=r->controlled && r->company;
    bool keep_eating=adapting && (r->controlled?inventory_has_auto_eat(&r->inventory):inventory_has_items(&r->inventory));
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    bool outside=(needs.managed || wild) && (temperature.outside || (travelling && !r->placed));
    float decay=outside?p->outside_decay_mult:1.f;
    int shock=outside?p->outside_will_shock:0;
    NeedRates rates={qlcg_life_need_rate(p->base.satiety_decay*decay*(wild && !activity?1./3:1)),
        qlcg_life_need_rate(p->base.energy_decay*decay),qlcg_life_need_rate(4*p->base.sleep_recovery),
        qlcg_life_need_rate(p->base.social_decay*decay/(wild?3.:4.))};
    bool has_food=needs.managed && inventory_has_items(&r->inventory);
    bool auto_food=has_food && inventory_has_auto_eat(&r->inventory);
    if (needs.managed && needs.camp) coarse_meal(r,p,needs);
    int64_t lived=0;
    while (minutes>0) {
        if (needs.managed || wild) {
            if (r->energy<=p->base.rest_threshold) r->physiology_rest=true;
            else if (r->energy>=p->base.wake_threshold) r->physiology_rest=false;
        }
        int64_t minute=from+lived;
        int64_t local=minute+temperature.offset;
        int clock=wild?qlcg_life_minute_of_day(local):0;
        bool wild_night=wild && (clock<qlcg_doll_personality_wake(p) || clock>=qlcg_doll_personality_bed(p,true));
        bool resting=needs.rest || r->physiology_rest;
        bool sheltered_rest=altar || (needs.managed?resting:
            r->indoor || wild_night || (!r->moving && r->routine_state==DOLL_STATE_SLEEP));
        int64_t step=qlcg_doll_combat_span_for(r,minutes,sheltered_rest);
        bool social_changes=company?r->social<QLCG_LIFE_NEED_MAX:r->social>0;
        bool energy_changes=activity?r->energy>0:r->energy<QLCG_LIFE_NEED_MAX;
        if ((adapting && (r->satiety || social_changes || energy_changes || keep_eating)) ||
            (altar && r->will<QLCG_LIFE_NEED_MAX) || changing_thermal_wear(r->temperature,target)) step=1;
        if (needs.managed) step=needs_span(r,p,minute,step,rates,needs,has_food,auto_food);
        if (!altar && step>1) {
            int64_t phase=minute%15;
            if (phase<0) phase+=15;
            if (r->will_shock || r->combat.bleeding) {
                if (15-phase<step) step=15-phase;
            } else {
                int goal=qlcg_clampi(qlcg_doll_will_target(r)-shock,0,QLCG_LIFE_NEED_MAX);
                bool up=r->will<goal && goal>=720 && !qlcg_doll_in_danger(r);
                bool dn=r->will>goal && (shock || will_under_stress(r));
                if (up || dn) {
                    if (needs.managed) {
                        if (r->satiety>=650) step=limit_will_need(minute,step,phase,rates.satiety,r->satiety-649);
                        else if (r->satiety>=400) step=limit_will_need(minute,step,phase,rates.satiety,r->satiety-399);
                        else if (r->satiety>=200) step=limit_will_need(minute,step,phase,rates.satiety,r->satiety-199);
                        if (resting) {
                            int amt=r->energy==0?1:r->energy<200?200-r->energy:r->energy<650?650-r->energy:0;
                            step=limit_will_need(minute,step,phase,rates.recovery,amt);
                        } else {
                            int amt=r->energy>=650?r->energy-649:r->energy>=200?r->energy-199:r->energy;
                            step=limit_will_need(minute,step,phase,rates.energy,amt);
                        }
                        if (r->social>=650) step=limit_will_need(minute,step,phase,rates.social,r->social-649);
                        else if (r->social>=350) step=limit_will_need(minute,step,phase,rates.social,r->social-349);
                        else if (r->social>=150) step=limit_will_need(minute,step,phase,rates.social,r->social-149);
                    }
                    int ticks=0;
                    if (up) ticks=r->will<=300?1:(goal==QLCG_LIFE_NEED_MAX?QLCG_LIFE_NEED_MAX-r->will:0);
                    else if (r->will==QLCG_LIFE_NEED_MAX) ticks=1;
                    else if (r->will>300) ticks=goal<=300?r->will-300:0;
                    else if (!qlcg_doll_in_danger(r)) ticks=1;
                    if (ticks>0 && (int64_t)ticks*15-phase<step) step=(int64_t)ticks*15-phase;
                }
            }
        }

        r->temperature=approach_temperature(r->temperature,target,step);
        double rate=body_wear_rate(r,quality);
        double remaining=r->durability/rate;
        if (remaining<=step) {r->durability=0;return (lived+remaining)/LIFE_DAY_MINUTES;}
        r->durability-=step*rate;
        if (r->will_shock) {
            int64_t drop=altar?3*step:elapsed_ticks(minute,step,20);
            r->will_shock=(uint16_t)(r->will_shock>drop?r->will_shock-drop:0);
        }
        if (r->combat.struck) {
            qlcg_doll_combat_advance_for(r,step,quality,sheltered_rest);
            if (r->durability<=0) return (lived+step)/(double)LIFE_DAY_MINUTES;
        }
        if (r->gestation_minutes>0)
            r->gestation_minutes=step>=r->gestation_minutes?-1:r->gestation_minutes-(int32_t)step;
        int prayer=(int)(step>DOLL_ALTAR_MINUTES_MAX?DOLL_ALTAR_MINUTES_MAX:step);
        r->altar_minutes=(uint16_t)qlcg_clampi(r->altar_minutes+(altar?prayer:-prayer),0,DOLL_ALTAR_MINUTES_MAX);
        if (r->will<QLCG_LIFE_NEED_MAX || r->social<QLCG_LIFE_NEED_MAX) r->altar_full_will=false;
        if (altar && r->will<QLCG_LIFE_NEED_MAX) {
            r->will=qlcg_life_add_need(r->will,2);
            if (r->will==QLCG_LIFE_NEED_MAX && r->social==QLCG_LIFE_NEED_MAX) r->altar_full_will=true;
        } else if (!altar) {
            int64_t ticks=elapsed_ticks(minute,step,15);
            if (ticks>0) {
                int change=(int)(ticks>QLCG_LIFE_NEED_MAX?QLCG_LIFE_NEED_MAX:ticks);
                int goal=qlcg_clampi(qlcg_doll_will_target(r)-shock,0,QLCG_LIFE_NEED_MAX);
                if (r->will<goal && goal>=720 && !qlcg_doll_in_danger(r))
                    r->will=(uint16_t)qlcg_clampi((int)r->will+change,0,goal);
                else if (r->will>goal && (shock || will_under_stress(r)))
                    r->will=(uint16_t)qlcg_clampi((int)r->will-change,goal,QLCG_LIFE_NEED_MAX);
            }
        }
        if (needs.managed) {
            r->satiety=qlcg_life_add_need(r->satiety,-qlcg_life_need_delta(minute,step,rates.satiety));
            r->energy=qlcg_life_add_need(r->energy,qlcg_life_need_delta(minute,step,resting?rates.recovery:-rates.energy));
            r->social=qlcg_life_add_need(r->social,-qlcg_life_need_delta(minute,step,rates.social));
            if (has_food && (r->satiety<=350 || (auto_food && r->satiety<=p->base.meal_threshold))) {
                if (auto_food && !qlcg_doll_auto_eat(NULL,r,true)) auto_food=false;
                while (r->satiety<=350 && qlcg_doll_auto_eat(NULL,r,false)) {}
                has_food=inventory_has_items(&r->inventory);
            }
            int meal_clock=needs.time.clock+(int)(minute+step-1-from);
            if (needs.ration && !needs.visible_meals && !r->combat.unconscious &&
                r->satiety<=300 && r->meal_day!=needs.time.day && meal_clock>=360 && meal_clock<1260)
                qlcg_life_serve_ration(needs.camp,r,needs.time.day);
        }
        if (r->controlled && step==1) {
            bool social_tick=elapsed_ticks(minute,1,3)!=0;
            if (activity || social_tick) r->satiety=qlcg_life_add_need(r->satiety,-1);
            if (keep_eating && r->satiety<=625 && !qlcg_doll_auto_eat(NULL,r,true)) keep_eating=false;
            r->energy=qlcg_life_add_need(r->energy,activity?-1:4);
            if (social_tick) r->social=qlcg_life_add_need(r->social,company?1:-1);
        }
        if (wild && step==1) {
            bool waking=!wild_night && !r->physiology_rest && !temperature.sheltered;
            if (r->task==DOLL_LIFE_MEAL && r->self_meal && minute>=r->until_minute) qlcg_life_routine(r);
            if (waking && keep_eating && !r->combat.unconscious) {
                LifeTime time={.minute=minute,.clock=clock,.day=qlcg_doll_game_day(local)};
                uint8_t slot=r->following_player || r->battle_opponent.id?0:qlcg_life_claim_self_meal(r,p,time,false,true);
                if (slot && qlcg_life_eat_carried_meal(r,slot)) {
                    qlcg_life_start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,DOLL_LIFE_NO_TARGET,minute+qlcg_life_self_meal_duration(p,slot));
                    r->moving=r->active_motion=false;r->wild_mode=DOLL_WILD_NONE;r->self_meal=slot;
                }
                if (r->satiety<=p->base.meal_threshold && !qlcg_doll_auto_eat(NULL,r,true) &&
                    r->satiety<=qlcg_clampi(p->base.meal_threshold-205,220,600))
                    keep_eating=qlcg_doll_auto_eat(NULL,r,false);
            }
            r->satiety=qlcg_life_add_need(r->satiety,-qlcg_life_need_delta(minute,1,rates.satiety));
            r->energy=qlcg_life_add_need(r->energy,qlcg_life_need_delta(minute,1,waking && activity?-rates.energy:rates.recovery));
            r->social=qlcg_life_add_need(r->social,-qlcg_life_need_delta(minute,1,rates.social));
            r->routine_state=waking?DOLL_STATE_WATCH:DOLL_STATE_SLEEP;
        }
        if (needs.managed || (adapting && step==1)) {
            check_miscarriage(r,minute+step);
            if (r->durability<=0) return (lived+step)/(double)LIFE_DAY_MINUTES;
        }
        lived+=step;minutes-=step;
    }
    if (r->placed && r->age_days<22*QLCG_DOLL_YEAR_DAYS) {
        const QlcgDollType *type=qlcg_doll_type_for(r->role,r->id);
        float old_height=qlcg_doll_body_height(qlcg_doll_body(r,type));
        r->age_days+=lived/(double)LIFE_DAY_MINUTES;
        r->eye_y+=(qlcg_doll_body_height(qlcg_doll_body(r,type))-old_height)*.94f;
    } else r->age_days+=lived/(double)LIFE_DAY_MINUTES;
    return -1;
}

static double age_body(QlcgDollLifeResident *r,int64_t from,int64_t minutes,BodyTemperature temperature,
                       bool travelling,bool altar,DollQuality quality) {
    return advance_body_segment(r,from,minutes,temperature,travelling,altar,quality,(LifeNeeds){0});
}

static float local_temperature(const MacroWorld *w,int cell,int32_t day) {
    QlcgClimateSeason climate;
    CalendarSnapshot date={.jdn=day==INT32_MIN?0:2440588+day,.day_frac=.5};
    const CalendarSnapshot *sample=w->plant_calendar;
    if (sample && day!=INT32_MIN) sample=&date;
    qlcg_climate_season_at(w,cell,sample,&climate);
    return climate.temperature;
}
static BodyTemperature body_temperature_at(const MacroWorld *home,const TerritoryFaction *f,
        const QlcgDollLifeResident *r,LifeTemperature *last,int32_t day) {
    const MacroWorld *place=r->placed?qlcg_infinite_find(home,r->plane_x,r->plane_z):home;
    BodyTemperature result={.ambient=20,.outside=r->placed || !f};
    if (!place || !place->cell_count) return result;
    float x=r->placed || !f?r->wx:f->wx+r->x;
    float z=r->placed || !f?r->wz:f->wz+r->z;
    if (r->placed && !r->controlled) {
        if (!qlcg_world_flat(place) && place->circumference>0)
            result.offset=qlcg_timezone_offset_min(x,place->circumference);
        if (f) result.outside=place!=home || !qlcg_life_owns_position(home,f,x,z);
        else if (isfinite(x) && isfinite(z)) {
            QlcgCivTerritory land;
            result.outside=!qlcg_civ_territory_at(place,(int)floorf(x/CHUNK_SIZE),(int)floorf(z/CHUNK_SIZE),&land) ||
                !land.type;
        }
    }
    int cell=qlcg_world_cell_at_wxz(place,x,z);
    float value;
    if (last && last->world==place && last->cell==cell && last->day==day) value=last->value;
    else {
        value=local_temperature(place,cell,day);
        if (last) *last=(LifeTemperature){place,cell,day,value};
    }
    result.ambient=value;
    if(r->placed || r->cave_feet) {
        float y=r->eye_y;
        if(!r->placed) {
            const QlcgDollType *type=qlcg_doll_settlement_type(f,r->role,r->id);
            y=r->cave_y+.94f*qlcg_doll_body_height(qlcg_doll_body(r,type));
        }
        result.ambient=qlcg_cave_ambient_temperature(NULL,place,x,y,z,value,&result.sheltered);
    }
    return result;
}
static BodyTemperature body_temperature(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,
                                        LifeTemperature *last) {
    return body_temperature_at(w,f,r,last,INT32_MIN);
}

static BodyTemperature camp_body_temperature_at(const MacroWorld *w,const TerritoryFaction *f,
        const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *r,LifeTemperature *last,int32_t day) {
    BodyTemperature result=body_temperature_at(w,f,r,last,day);
    if ((camp->caravan.members&(1u<<r->slot)) && !r->controlled) {
        if (camp->caravan.storm && !result.sheltered && !r->indoor) result.ambient-=4.f;
        if (camp->caravan.heated) result.ambient+=qlcg_clampf(14.f-result.ambient,0,8.f);
    }
    return result;
}

static BodyTemperature camp_body_temperature(const MacroWorld *w,const TerritoryFaction *f,
        const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *r,LifeTemperature *last) {
    return camp_body_temperature_at(w,f,camp,r,last,INT32_MIN);
}

QlcgDollLifeResident *qlcg_life_choose_heir(const MacroWorld *w,QlcgDollLifeCamp *camp,
                                       QlcgDollFamilyRef parent,uint32_t leader,const double *durability) {
    int best_group=-1;
    double highest=-1;
    QlcgDollLifeResident *best=NULL;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->id==leader || r->durability<=0) continue;
        const QlcgDollFamilyNode *node=parent.id?qlcg_doll_family_node(w,qlcg_doll_family_ref(w,r)):NULL;
        bool child=node && (qlcg_doll_family_same(parent,node->parents[0]) ||
                            qlcg_doll_family_same(parent,node->parents[1]));
        int group=2*child+!(qlcg_doll_away(camp)&(1u<<i));
        double left=durability?durability[i]:r->durability;
        if (!best || group>best_group || (group==best_group &&
            (left>highest || (left==highest && r->id<best->id)))) {
            best=r;best_group=group;highest=left;
        }
    }
    return best;
}

uint32_t qlcg_doll_heir(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp) {
    if (!w || !f || !camp || !f->leader_id) return 0;
    QlcgDollLifeCamp *c=(QlcgDollLifeCamp *)camp;
    QlcgDollLifeResident *leader=qlcg_life_resident_at(c,f->leader_id);
    if (!leader) return 0;
    const QlcgDollLifeResident *heir=qlcg_life_choose_heir(w,c,qlcg_doll_family_ref(w,leader),leader->id,NULL);
    return heir?heir->id:0;
}

void qlcg_life_elect_leader(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeResident *best) {
    if (!qlcg_doll_named(best) && best->age_days>0) {
        const char *name=qlcg_culture_pick_name(w,f,best->id,false);
        snprintf(best->name,sizeof(best->name),"%s",name?name:tr("doll.resident"));
    }
    f->leader_id=best->id;
    snprintf(f->leader_name,sizeof(f->leader_name),"%s",best->name);
    qlcg_doll_family_sync(w,best);
}

/* 同刻损坏先结算，再选首领。 */
void qlcg_life_age_camp_span(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,
                          double start,bool losses_possible) {
    QlcgDollLifeResident original[QLCG_LIFE_RESIDENTS];
    double loss[QLCG_LIFE_RESIDENTS];
    LifeTemperature temperature={0};
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (losses_possible) original[i]=*r;
        loss[i]=age_body(r,from,elapsed,elapsed?camp_body_temperature(w,f,camp,r,&temperature):(BodyTemperature){20},
                         (qlcg_doll_away(camp)&(1u<<i))!=0,at_friendly_altar(w,f,r),(DollQuality)w->opt.doll_quality);
    }
    while (camp->active_slots) {
        double event=INFINITY;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&(1u<<i)) && loss[i]>=0)
            event=fmin(event,loss[i]);
        if (!isfinite(event)) return;
        QlcgDollLifeResident *leader=qlcg_life_resident_at(camp,f->leader_id);
        QlcgDollFamilyRef parent=leader?qlcg_doll_family_ref(w,leader):(QlcgDollFamilyRef){0};
        uint32_t broken=0;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&(1u<<i)) && loss[i]>=0 && loss[i]<=event+1e-10) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (r->controlled && w->opt.play_mode==PLAY_MODE_SURVIVAL) f->rebuilding_host=true;
            int job=qlcg_doll_job(r->role);
            if (job>=0 && f->occupations[job]) f->occupations[job]--;
            int64_t death_minute=from+(int64_t)ceil(event*LIFE_DAY_MINUTES);
            if (r->sim_ready && r->last_sim_minute<death_minute) death_minute=r->last_sim_minute;
            qlcg_doll_chronicle_death(w,f,r,death_minute);
            if (qlcg_doll_ops_hooks()->armies_remove_members)
                qlcg_doll_ops_hooks()->armies_remove_members(w,f->id,1u<<i);
            qlcg_life_retire_resident(w,f,camp,i);
            camp->active_slots&=~(1u<<i);
            broken|=1u<<i;
        }
        if (qlcg_doll_ops_hooks()->caravan_remove) qlcg_doll_ops_hooks()->caravan_remove(w,camp,broken,true);
        qlcg_doll_repair_links(camp);camp->revision++;
        qlcg_civ_population_changed(w,f);
        bool expanded=false;
        if (!camp->active_slots && camp->bucket_count) {
            if (qlcg_doll_ops_hooks()->buckets_expand)
                qlcg_doll_ops_hooks()->buckets_expand(w,f,camp,from+(int64_t)ceil(event*LIFE_DAY_MINUTES));
            expanded=camp->active_slots!=0;
        }
        if (!camp->active_slots && f->additional_residents) {
            for (int i=0;i<QLCG_LIFE_RESIDENTS && f->additional_residents;i++) if (!(camp->reclaim_slots&(1u<<i))) {
                if (!qlcg_life_move_town_resident(w,f,camp,f->additional_residents-1,i,(from+elapsed)*60000.)) break;
                loss[i]=-1;
            }
            if (camp->active_slots) {
                for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {qlcg_life_elect_leader(w,f,camp->residents+i);break;}
                w->territory_revision++;
                return;
            }
        }
        if (!camp->active_slots) {
            if (!camp->bucket_count && !f->additional_residents && !camp->reclaim_slots &&
                qlcg_lot_abandon(w,f,start+event,(from+event*LIFE_DAY_MINUTES)*60000.0)) {
                qlcg_doll_life_drop_camp(w,f->id);
            } else {
                f->leader_id=0;f->leader_name[0]=0;
                w->territory_revision++;
            }
            return;
        }
        if (!expanded && qlcg_life_resident_at(camp,f->leader_id)) continue;
        double remaining[QLCG_LIFE_RESIDENTS]={0};
        double minutes=event*LIFE_DAY_MINUTES;
        int64_t whole=(int64_t)floor(minutes);
        uint32_t local=camp->active_slots&~qlcg_doll_away(camp);
        if (!local && qlcg_doll_ops_hooks()->caravan_recall) qlcg_doll_ops_hooks()->caravan_recall(w,camp);
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            double left=r->durability;
            if (losses_possible && !expanded) {
                QlcgDollLifeResident at=original[i];
                bool travelling=(qlcg_doll_away(camp)&(1u<<i))!=0;
                age_body(&at,from,whole,camp_body_temperature(w,f,camp,&at,&temperature),
                         travelling,at_friendly_altar(w,f,&at),(DollQuality)w->opt.doll_quality);
                left=at.durability-(minutes-whole)*body_wear_rate(&at,(DollQuality)w->opt.doll_quality);
            }
            remaining[i]=left;
        }
        QlcgDollLifeResident *best=qlcg_life_choose_heir(w,camp,parent,0,remaining);
        if (best) {qlcg_life_elect_leader(w,f,best);w->territory_revision++;}
        if (expanded) return;
    }
}

static void remove_independent(MacroWorld *w,QlcgDollLifeResident **link,int64_t minute) {
    QlcgDollLifeResident *r=*link;
    qlcg_doll_chronicle_death(w,NULL,r,minute);
    if (qlcg_doll_ops_hooks()->army_end_exile) qlcg_doll_ops_hooks()->army_end_exile(w,r->id);
    qlcg_doll_unplace(w,NULL,r);
    *link=r->next_independent;
    if (w->doll_life) w->doll_life->independent_bands_ready=false;
    free(r);
}

int qlcg_doll_apply_strike(MacroWorld *actor_home,int faction,QlcgDollLifeResident *actor,
        MacroWorld *home,int target_faction,QlcgDollLifeResident *r,QlcgDollHitPart part,InventoryItem weapon,
        int power,uint32_t roll,int64_t minute) {
    if (!r || r==actor) return 0;
    Inventory *live=qlcg_doll_social_inventory(home,r);
    if (live!=&r->inventory) r->inventory=*live;
    int damage=qlcg_doll_combat_hit_ex(r,part,power,qlcg_doll_damage_type(weapon),
                       qlcg_doll_armor_pen(weapon),(DollQuality)home->opt.doll_quality,roll);
    if (!damage) return 0;
    const TerritoryFaction *f=target_faction>=0?home->factions+target_faction:NULL;
    if (!inventory_scope_applies(home->inventory_rules.no_wear,r->controlled,f && f->is_player))
        inventory_wear_equipped(&r->inventory,qlcg_doll_armor_slot(part),INV_WEAR_POINT);
    if (live!=&r->inventory) *live=r->inventory;
    qlcg_doll_reputation_attack(actor_home,faction,actor,home,target_faction,r,minute);
    if (r->durability<=0) qlcg_doll_chronicle_death(home,f,r,minute);
    return damage;
}

int qlcg_doll_strike_from(MacroWorld *world,QlcgDollRef actor_ref,QlcgDollRef target,QlcgDollHitPart part,
                          InventoryItem weapon,int power,uint32_t roll,double unix_ms) {
    int64_t minute;
    if (!world || !qlcg_life_clock_minute(unix_ms,&minute)) return 0;
    MacroWorld *home=NULL;
    int faction=-1;
    QlcgDollLifeResident *r=qlcg_doll_resolve(world,target,&home,&faction);
    if (home && (!home->life_clock_ready || minute!=home->life_minute)) {
        qlcg_doll_life_clock(home,unix_ms);
        r=qlcg_doll_resolve(world,target,&home,&faction);
    }
    if (!r && home && faction>=0 && qlcg_doll_life_ensure_resident(home,home->factions+faction,target.id,unix_ms))
        r=qlcg_doll_member(home,faction,target.id);
    if (!r || r->controlled) return 0;
    MacroWorld *actor_home=NULL;
    int actor_faction=-1;
    QlcgDollLifeResident *actor=actor_ref.id?qlcg_doll_resolve(world,actor_ref,&actor_home,&actor_faction):NULL;
    int damage=qlcg_doll_apply_strike(actor_home,actor_faction,actor,home,faction,r,part,weapon,power,roll,minute);
    if (!damage) return 0;
    if (r->durability>0) return damage;
    if (faction>=0) {
        TerritoryFaction *f=home->factions+faction;
        qlcg_life_age_camp_span(home,f,qlcg_life_camp_mutable(home,f),home->life_minute,0,home->life_days,true);
    } else {
        QlcgDollLifeResident **link=&home->independent;
        while (*link!=r) link=&(*link)->next_independent;
        remove_independent(home,link,minute);
    }
    return damage;
}

int qlcg_doll_strike_item(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,InventoryItem weapon,
                         int power,uint32_t roll,double unix_ms) {
    return qlcg_doll_strike_from(world,(QlcgDollRef){0},target,part,weapon,power,roll,unix_ms);
}

int qlcg_doll_strike(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,int power,bool edged,
                     uint32_t roll,double unix_ms) {
    return qlcg_doll_strike_item(world,target,part,edged?INV_ITEM_LONGSWORD:INV_ITEM_NONE,power,roll,unix_ms);
}

static bool newborn(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,QlcgDollLifeResident *mother,
                    int64_t minute,int64_t remaining,QlcgDollLifeResident **independents) {
    QlcgDollClan clan=mother->clan;
    if (!clan.serial && !qlcg_doll_found_clan(w,&clan,qlcg_culture_pick_name(w,f,mother->id,true))) return false;
    int slot=0;
    while (camp && slot<QLCG_LIFE_RESIDENTS && ((camp->active_slots|camp->reclaim_slots)&(1u<<slot))) slot++;
    bool housed=camp && slot<QLCG_LIFE_RESIDENTS;
    QlcgDollLifeResident local,*child;
    if (housed) {
        local=qlcg_life_make_camp_body(w,f,camp,slot);
        child=&local;
    } else {
        child=qlcg_life_make_independent(w);
        if (!child) return false;
    }
    child->clan=clan;
    child->age_days=0;
    child->sim_ready=true;child->last_sim_minute=minute;
    child->routine_state=DOLL_STATE_WATCH;
    child->home=mother->home;
    child->x=mother->x+.65f;child->z=mother->z;child->yaw=mother->yaw;
    bool away=mother->placed && (mother->plane_x!=w->opt.plane_x || mother->plane_z!=w->opt.plane_z ||
                                fabsf(mother->x)>16 || fabsf(mother->z)>16);
    bool lost=false;
    if (!housed || away) {
        child->placed=true;
        child->plane_x=mother->placed?mother->plane_x:w->opt.plane_x;
        child->plane_z=mother->placed?mother->plane_z:w->opt.plane_z;
        child->wx=(mother->placed || !f?mother->wx:f->wx+mother->x)+.65f;
        child->wz=mother->placed || !f?mother->wz:f->wz+mother->z;
        MacroWorld *place=qlcg_infinite_find(w,child->plane_x,child->plane_z);
        if (!place) {if (!housed) free(child);return false;}
        float ground=0;
        if (mother->placed) {
            const QlcgDollType *type=qlcg_doll_resident_type(w,f,mother);
            ground=mother->eye_y-qlcg_doll_body_height(qlcg_doll_body(mother,type))*.94f;
        } else if (place->height) ground=qlcg_sample_macro_height(place,child->wx,child->wz);
        const QlcgDollType *type=qlcg_doll_settlement_type(housed?f:NULL,child->role,child->id);
        child->eye_y=ground+qlcg_doll_body_height(qlcg_doll_body(child,type))*.94f;
        lost=!housed && remaining>0 && age_body(child,minute,remaining,body_temperature(w,NULL,child,NULL),false,false,(DollQuality)w->opt.doll_quality)>=0;
        if (!lost && !qlcg_life_index_resident(w,housed?f:NULL,child,true)) {if (!housed) free(child);return false;}
    } else {
        child->plane_x=w->opt.plane_x;child->plane_z=w->opt.plane_z;
    }
    if (!qlcg_doll_family_birth(w,housed?f->id:-1,child,f?f->id:-1,mother)) {
        if (child->placed && !lost) qlcg_life_index_resident(w,housed?f:NULL,child,false);
        if (!housed) free(child);
        return false;
    }
    if (housed) {
        camp->residents[slot]=*child;
        camp->active_slots|=1u<<slot;
        f->occupations[DOLL_ROLE_GATHER]++;
        if (child->placed) w->placed_count++;
        qlcg_doll_repair_links(camp);
        qlcg_civ_population_changed(w,f);
        camp->revision++;
    } else if (!lost) qlcg_life_add_independent(w,independents,child);
    else free(child);
    mother->clan=clan;
    qlcg_doll_family_sync(w,mother);
    return true;
}

void qlcg_life_age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,double start) {
    while (elapsed>0 && camp->active_slots) {
        int64_t step=elapsed;
        double shortest=INFINITY;
        uint32_t pregnancies=0;
        const double wear_limit=1.6/LIFE_DAY_MINUTES;
        bool combat_loss=false;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
            const QlcgDollLifeResident *r=camp->residents+i;
            if (r->combat.quiet || r->combat.bleeding) {
                combat_loss=true;
                step=qlcg_doll_away(camp)?1:qlcg_doll_combat_span(&r->combat,step);
            }
            shortest=fmin(shortest,r->durability-(r->gestation_minutes?QLCG_DOLL_GESTATION_DAYS:0));
            if (r->gestation_minutes) pregnancies|=1u<<i;
            if (r->gestation_minutes>0 && r->gestation_minutes<step) step=r->gestation_minutes;
            if (qlcg_doll_away(camp)&(1u<<i)) {
                double remaining=r->durability/wear_limit;
                if (r->gestation_minutes && qlcg_doll_in_danger(r)) step=1;
                else if (remaining<step) step=(int64_t)fmax(1,ceil(remaining));
            }
        }
        qlcg_life_age_camp_span(w,f,camp,from,step,start,combat_loss || shortest<=step*wear_limit+1e-9);
        if (!qlcg_life_camp_mutable(w,f)) return;
        from+=step;elapsed-=step;start+=step/(double)LIFE_DAY_MINUTES;
        for (int i=0;pregnancies && i<QLCG_LIFE_RESIDENTS;i++) if (pregnancies&camp->active_slots&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (r->gestation_minutes<0 && newborn(w,f,camp,r,from,elapsed,&w->independent))
                finish_gestation(r);
        }
    }
}

void qlcg_doll_set_event_rules(MacroWorld *w,const QlcgDollEventRules *rules) {
    struct QlcgDollLife *state=w?qlcg_life_state(w):NULL;
    if (state) state->events=rules?*rules:(QlcgDollEventRules){0};
}

typedef struct { int64_t minute; QlcgDollLifeResident *r; const QlcgDollEventRules *rules; } LifeEventWindow;

static void first_life_event(int64_t minute,QlcgDollEvent event,uint32_t roll,void *data) {
    (void)event;(void)roll;
    LifeEventWindow *window=data;
    if (minute<window->minute) window->minute=minute;
}

static void apply_life_event(int64_t minute,QlcgDollEvent event,uint32_t roll,void *data) {
    LifeEventWindow *window=data;
    window->rules->apply(window->r,minute,event,roll,window->rules->context);
}

static void life_events(LifeEventWindow *window,int64_t from,int64_t to,QlcgDollEventFn action) {
    if (!window->rules || !window->rules->apply) return;
    for (int event=0;event<DOLL_EVENT_COUNT;event++)
        qlcg_doll_tier_events(window->r->id,from,to,(QlcgDollEvent)event,
                             window->rules->daily_rate[event],action,window);
}

static int64_t next_local_boundary(LifeTime time,const QlcgDollPersonalityProfile *p,bool managed) {
    int boundaries[]={360,840,1080,1260,1440};
    int next=LIFE_DAY_MINUTES;
    for (unsigned i=0;i<sizeof(boundaries)/sizeof(*boundaries);i++)
        if (time.clock<boundaries[i] && boundaries[i]<next) next=boundaries[i];
    if (managed) {
        int bed=qlcg_doll_personality_bed(p,false);
        int personal[]={qlcg_doll_personality_wake(p),bed,qlcg_life_breakfast_start(p),LUNCH_START+45,DINNER_START+25,
                        qlcg_life_snack_start(bed,false)};
        for (unsigned i=0;i<sizeof(personal)/sizeof(*personal);i++)
            if (time.clock<personal[i] && personal[i]<next) next=personal[i];
    }
    return time.minute+next-time.clock;
}

bool qlcg_life_tier_advance_person(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
        QlcgDollLifeResident *r,int64_t to,QlcgDollLifeResident **arrivals,LifeTemperature *cached,
        bool visible_meals) {
    if (!r->sim_ready) {
        r->last_sim_minute=to;r->sim_ready=true;
    }
    if (r->durability<=0) return false;
    if (r->last_sim_minute>=to) return true;
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    bool travelling=camp && (qlcg_doll_away(camp)&(1u<<r->slot));
    bool managed=f && !r->controlled && (!r->placed || travelling);
    bool stage_meal=visible_meals && managed && camp && !travelling && r->tier_ready &&
        r->sim_tier<=DOLL_TIER_T5 && r->id!=camp->guard_owner && r->role!=DOLL_ROLE_PRIEST &&
        qlcg_doll_adult(r) && !qlcg_doll_work_blocked(r) && r->energy>=p->base.rest_threshold && !r->physiology_rest &&
        (r->task==DOLL_LIFE_ROUTINE || r->task==DOLL_LIFE_MEAL);
    int32_t meal_day=stage_meal?qlcg_life_time(w,f,to).day:INT32_MIN;
    DollQuality quality=(DollQuality)w->opt.doll_quality;
    LifeEventWindow events={.r=r,.rules=w->doll_life?&w->doll_life->events:NULL};
    bool altar=!r->prayer.sampled && at_friendly_altar(w,f,r);
    int64_t age_start=r->last_sim_minute;
    double age0=r->age_days;
    bool jumping=w->doll_life && w->doll_life->jumping;
    while (r->last_sim_minute<to) {
        int64_t from=r->last_sim_minute;
        LifeTime time=f?qlcg_life_time(w,f,from):(LifeTime){.minute=from,.clock=qlcg_life_minute_of_day(from)};
        int64_t end=next_local_boundary(time,p,managed && !jumping);
        int hour=time.clock/60;
        if (r->tier_ready && r->sim_tier<=DOLL_TIER_T5 && end-from>60-time.clock%60) end=from+60-time.clock%60;
        int64_t midnight=from+1440-qlcg_life_minute_of_day(from);
        if (midnight<end) end=midnight;
        if (to<end) end=to;
        if (r->gestation_minutes>0 && end-from>r->gestation_minutes) end=from+r->gestation_minutes;
        events.minute=end;
        life_events(&events,from,end,first_life_event);
        end=events.minute;

        int32_t day=qlcg_doll_game_day(from);
        BodyTemperature ambient=camp?camp_body_temperature_at(w,f,camp,r,cached,day):
            body_temperature_at(w,NULL,r,cached,day);
        if (w->plant_calendar && !ambient.sheltered) {
            float day_night=(r->tier_ready && r->sim_tier<=DOLL_TIER_T5)?
                3.0f*cosf(QLCG_TAU*(hour+.5f-14.f)/24.f):
                time.clock>=360 && time.clock<1080?1.55f:-1.55f;
            ambient.ambient+=day_night;
        }
        int64_t ticks=end-from;
        bool ration=managed && !jumping && qlcg_civ_economy_ration(w,f,time.utc_day);
        bool on_watch=r->task==DOLL_LIFE_SHIFT || (camp && r->id==camp->guard_owner && r->task!=DOLL_LIFE_REST);
        bool rest=managed && !on_watch && (time.clock<qlcg_doll_personality_wake(p) || time.clock>=qlcg_doll_personality_bed(p,false));
        LifeNeeds needs={.managed=managed,.rest=rest,.ration=ration,.visible_meals=jumping || (stage_meal && time.day==meal_day),
                         .camp=jumping?NULL:camp,.time=time};
        double loss=advance_body_segment(r,from,ticks,ambient,travelling,altar,quality,needs);
        r->last_sim_minute=end;
        if (loss>=0) {
            r->last_sim_minute=from+(int64_t)ceil(loss*LIFE_DAY_MINUTES);
            if (!r->placed) r->age_days=age0+(r->last_sim_minute-age_start)/(double)LIFE_DAY_MINUTES;
            return false;
        }
        life_events(&events,end-1,end,apply_life_event);
        if (r->durability<=0) {
            if (!r->placed) r->age_days=age0+(r->last_sim_minute-age_start)/(double)LIFE_DAY_MINUTES;
            return false;
        }
        if (r->gestation_minutes<0 && newborn(w,f,camp,r,end,0,arrivals)) finish_gestation(r);
    }
    if (!r->placed) r->age_days=age0+(r->last_sim_minute-age_start)/(double)LIFE_DAY_MINUTES;
    return true;
}


static int64_t tier_lifecycle_boundary(const QlcgDollLifeCamp *camp,DollQuality quality,int64_t end) {
    int64_t next=end;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!r->sim_ready || r->last_sim_minute>=next || r->durability<=0) continue;
        int64_t available=next-r->last_sim_minute;
        double rate=1.6/1440.+qlcg_doll_bleed_rate_for(r,quality);
        double trauma=r->combat.quiet?qlcg_doll_combat_trauma_loss(&r->combat,quality):0.;
        double safe=(r->durability-trauma)/rate;
        if (safe<available) next=r->last_sim_minute+(int64_t)fmax(1.,floor(safe));
        if (r->gestation_minutes && r->last_sim_minute<next) {
            int64_t span=r->gestation_minutes>0?r->gestation_minutes:1;
            if (r->will<=1 || r->satiety<=next-r->last_sim_minute ||
                r->social<=(next-r->last_sim_minute)/3+1 || trauma>0) span=1;
            if (span<next-r->last_sim_minute) next=r->last_sim_minute+span;
        }
    }
    return next;
}


void qlcg_life_tier_age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,uint32_t mask,int64_t minute,
                         bool visible_meals) {
    LifeTemperature temperature={0};
    DollQuality quality=(DollQuality)w->opt.doll_quality;
    bool prayer=w->lots && (qlcg_faction_policy_effective(w,f)&QLCG_FACTION_POLICY_PRAYER);
    bool altar_checked=false,has_altar=false;
    for (;;) {
        int64_t lifecycle=tier_lifecycle_boundary(camp,quality,minute),end=lifecycle;
        uint32_t scheduled=(w->doll_life && w->doll_life->jumping)?0:qlcg_life_tier_tea_boundary(w,f,camp,mask,&end);
        uint32_t current=end==lifecycle && lifecycle<minute?camp->active_slots:(mask|scheduled)&camp->active_slots;
        bool broken=false;
        LifeTime time=prayer?qlcg_life_time(w,f,end):(LifeTime){0};
        for (uint32_t slots=current;slots;slots&=slots-1) {
            QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
            int64_t before=r->sim_ready?r->last_sim_minute:end;
            if (!qlcg_life_tier_advance_person(w,f,camp,r,end,&w->independent,&temperature,visible_meals)) {
                broken=true;
                continue;
            }
            if (prayer && end>before && qlcg_life_coarse_prayer_body(w,f,r)) {
                int finish=qlcg_life_prayer_batch_start(r)+PRAYER_MINUTES;
                int crossed=(time.clock-finish+LIFE_DAY_MINUTES)%LIFE_DAY_MINUTES;
                int32_t prayer_day=time.day-(time.clock<finish);
                if (end-crossed<=before || (r->prayer.completed && r->prayer.day==prayer_day)) continue;
                if (!altar_checked) {
                    float x,z;
                    has_altar=qlcg_lot_altar(w,f,&x,&z);
                    altar_checked=true;
                }
                if (has_altar) qlcg_life_finish_prayer(r,prayer_day);
            }
        }
        if (broken) {
            qlcg_life_age_camp_span(w,f,camp,end,0,w->life_days-(minute-end)/1440.,true);
            if (qlcg_life_camp_mutable(w,f)!=camp) return;
        }
        if (scheduled) qlcg_life_tier_finish_tea(w,f,camp,scheduled,qlcg_life_time(w,f,end));
        if (end==minute) return;
    }
}

static void collect_independent_bands(MacroWorld *w,struct QlcgDollLife *state) {
    for (int i=0;i<4;i++) state->independent_bands[i].count=0;
    for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent) {
        unsigned tier=r->tier_ready?r->sim_tier:DOLL_TIER_T8;
        if (tier>=DOLL_TIER_COUNT) continue;
        int band=(tier>DOLL_TIER_T2)+(tier>DOLL_TIER_T5)+(tier>DOLL_TIER_T7);
        IndependentBand *list=state->independent_bands+band;
        if (list->count==list->capacity) {
            if (list->capacity>SIZE_MAX/sizeof(*list->members)/2) return;
            size_t capacity=list->capacity?list->capacity*2:16;
            QlcgDollLifeResident **members=realloc(list->members,capacity*sizeof(*members));
            if (!members) return;
            list->members=members;list->capacity=capacity;
        }
        list->members[list->count++]=r;
    }
    state->independent_bands_ready=true;
}

void qlcg_life_tier_age_independents(MacroWorld *w,int64_t minute,int band,int first,int last,double deadline,
                                  QlcgDollLifeStats *stats) {
    QlcgDollLifeResident *arrivals=NULL;
    LifeTemperature temperature={0};
    struct QlcgDollLife *state=w->doll_life;
    uint32_t start=stats && state?state->independent_cursor[band]:0;
    if (stats && state && !state->independent_bands_ready) collect_independent_bands(w,state);
    bool exhausted=false;
    for (int pass=0;!exhausted && pass<(start?2:1);pass++) {
        const IndependentBand *list=stats && state && state->independent_bands_ready?state->independent_bands+band:NULL;
        size_t at=0;
        QlcgDollLifeResident **link=&w->independent;
        for (;;) {
            QlcgDollLifeResident *r=list?(at<list->count?list->members[at++]:NULL):*link;
            if (!r || (pass==1 && r->id>=start)) break;
            int tier=r->tier_ready?r->sim_tier:DOLL_TIER_T8;
            if (tier<first || tier>last || (pass==0 && r->id<start)) {
                if (!list) link=&r->next_independent;
                continue;
            }
            if (stats) stats->tiers[tier]++;
            bool due=!stats || r->durability<=0 || qlcg_doll_tier_minute_due(r,minute) ||
                (r->battle_opponent.id && r->battle_next_minute<=minute);
            if (due && stats && tier>DOLL_TIER_T2 && qlcg_now_ms()>=deadline) {
                stats->deferred++;stats->deferred_tiers[tier]++;
                if (state) state->independent_cursor[band]=r->id;
                exhausted=true;
                break;
            }
            if (due && r->battle_opponent.id) qlcg_life_tier_encounter(w,qlcg_doll_ref(w,-1,r->id),r,minute);
            if (due && state && stats) state->independent_cursor[band]=r->id+1;
            if (r->durability<=0 ||
                (due && !qlcg_life_tier_advance_person(w,NULL,NULL,r,minute,&arrivals,&temperature,false))) {
                while (*link!=r) link=&(*link)->next_independent;
                remove_independent(w,link,r->sim_ready && r->last_sim_minute<minute?r->last_sim_minute:minute);
                list=NULL;
            } else if (!list || !state->independent_bands_ready) {
                link=&r->next_independent;
                list=NULL;
            }
        }
    }
    while (arrivals) {
        QlcgDollLifeResident *r=arrivals;
        arrivals=r->next_independent;
        if (qlcg_life_tier_advance_person(w,NULL,NULL,r,minute,&arrivals,&temperature,false))
            qlcg_life_add_independent(w,&w->independent,r);
        else {
            qlcg_doll_unplace(w,NULL,r);
            free(r);
        }
    }
}


double qlcg_doll_settled_time(const MacroWorld *w,double unix_ms) {
    if (w && w->opt.artificial_enabled && w->civ_economy && w->life_clock_ready && w->last_civ_day!=INT_MIN &&
        floor(unix_ms/86400000.)>w->last_civ_day) return w->life_minute*60000.;
    return unix_ms;
}

static void tier_calendar(MacroWorld *w,double unix_ms,bool flush) {
    int64_t minute;
    if (!qlcg_life_clock_minute(unix_ms,&minute)) return;
    int64_t before=w->life_clock_ready?w->life_minute:minute;
    w->life_minute=minute;w->life_clock_ready=true;
    int64_t delta=minute-before;
    if (delta>0) w->life_days+=delta/1440.;
    if (!flush && delta>=0) {
        if (delta>0) qlcg_lot_expire(w,w->life_days);
        return;
    }
    Inventory *bag=w->active_host_inventory;
    QlcgDollLifeResident *host=bag?qlcg_doll_resolve(w,w->active_host,NULL,NULL):NULL;
    if (host && host->controlled) host->inventory=*bag;
    else bag=NULL;
    if (delta<0) {
        for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent)
            if (r->sim_ready) r->last_sim_minute+=delta;
    } else qlcg_life_tier_age_independents(w,minute,0,DOLL_TIER_T0,DOLL_TIER_T8,INFINITY,NULL);
    for (int i=0;w->opt.artificial_enabled && w->doll_life && i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
        if (!camp) continue;
        if (delta<0) {
            for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
                QlcgDollLifeResident *r=camp->residents+j;
                if (r->sim_ready) r->last_sim_minute+=delta;
                if (r->task!=DOLL_LIFE_ROUTINE) r->until_minute+=delta;
            }
            camp->last_minute+=delta;
            camp->bucket_day=qlcg_doll_game_day(minute);
        } else {
            qlcg_life_reclaim_pending(w,f,camp);
            for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
                QlcgDollLifeResident *r=camp->residents+j;
                if (r->battle_opponent.id) qlcg_life_tier_encounter(w,qlcg_doll_ref(w,i,r->id),r,minute);
            }
            qlcg_life_tier_age_camp(w,f,camp,camp->active_slots,minute,false);
            if (qlcg_life_camp_mutable(w,f)==camp && qlcg_doll_ops_hooks()->buckets_day)
                qlcg_doll_ops_hooks()->buckets_day(w,f,camp,qlcg_doll_game_day(minute));
        }
    }
    if (bag) {
        host=qlcg_doll_resolve(w,w->active_host,NULL,NULL);
        if (host && host->controlled) *bag=host->inventory;
        else if (!host) inventory_reset(bag);
    }
    if (flush) qlcg_lot_expire(w,w->life_days);
}

void qlcg_doll_life_calendar(MacroWorld *w,double unix_ms) {
    qlcg_doll_register_world_hooks();
    const QlcgDollOpsHooks *ops=qlcg_doll_ops_hooks();
    if (w && w->armies && ops && ops->armies_clock) ops->armies_clock(w,unix_ms,false);
    else qlcg_doll_life_step(w,unix_ms,false);
}

void qlcg_doll_life_clock(MacroWorld *w,double unix_ms) {
    qlcg_doll_register_world_hooks();
    const QlcgDollOpsHooks *ops=qlcg_doll_ops_hooks();
    if (w && w->armies && ops && ops->armies_clock) ops->armies_clock(w,unix_ms,true);
    else qlcg_doll_life_step(w,unix_ms,true);
}

void qlcg_doll_life_step(MacroWorld *w,double unix_ms,bool flush) {
    if (w) tier_calendar(w,unix_ms,flush);
}
