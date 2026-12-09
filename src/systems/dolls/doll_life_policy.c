#include "doll_life_internal.h"
#include "doll_social.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/world_coords.h"
#include "systems/civilization/world_governance.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/world_infinite.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/civilization/world_civ_economy.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <limits.h>
#include <math.h>
#include <string.h>

enum { PRAYER_START=360, PRAYER_END=540, PRAYER_WALK_LIMIT=30 };
enum { ENCLOSURE_RANGE=32, ENCLOSURE_SIDES=3 };

int qlcg_life_prayer_altar_slot(const LifeLayout *layout) {
    const QlcgCampNavCache *nav=layout->nav;
    if (!nav || nav->altar_slot<0 || nav->altar_slot>=nav->slot_count) return -1;
    const QlcgAffordance *slot=nav->slots+nav->altar_slot;
    return slot->kind==AFF_ALTAR && slot->x==layout->camp.priest_center[0] &&
           slot->z==layout->camp.priest_center[1]?nav->altar_slot:-1;
}

static void stop_policy_walk(QlcgDollLifeResident *r) {
    r->moving=false;r->nav_count=0;r->nav_index=0;r->walk_arrived=false;
}

void qlcg_life_guard_schedule(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time) {
    if (time.clock>=360 && time.clock<1260) {
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
            if (!camp->residents[i].controlled && camp->residents[i].task==DOLL_LIFE_SHIFT)
                qlcg_life_routine(camp->residents+i);
        camp->guard_owner=0;
        return;
    }
    int day=time.day-(time.clock<360);
    QlcgDollLifeResident *guard=qlcg_life_resident_at(camp,camp->guard_owner);
    if (!guard || guard->controlled || guard->placed || guard->role==DOLL_ROLE_PRIEST ||
        qlcg_doll_work_blocked(guard) || camp->guard_day!=day) {
        if (guard && !guard->controlled && guard->task==DOLL_LIFE_SHIFT) qlcg_life_routine(guard);
        int start=camp->guard_day==INT_MIN?DOLL_ROLE_PATROL:(int)((uint32_t)day%QLCG_LIFE_RESIDENTS);
        guard=NULL;
        int assigned=qlcg_governance_patrol_slot(w,f);
        if (assigned>=0 && camp->residents[assigned].task==DOLL_LIFE_ROUTINE) guard=camp->residents+assigned;
        else assigned=-1;
        for (int i=0;assigned<0 && i<QLCG_LIFE_RESIDENTS;i++) {
            int slot=(start+i)%QLCG_LIFE_RESIDENTS;
            QlcgDollLifeResident *candidate=camp->residents+slot;
            if (!(camp->active_slots&(1u<<slot)) || candidate->controlled || candidate->placed ||
                candidate->role==DOLL_ROLE_PRIEST || qlcg_doll_work_blocked(candidate) ||
                !qlcg_doll_adult(candidate) || candidate->task!=DOLL_LIFE_ROUTINE) continue;
            if (!guard || candidate->role==DOLL_ROLE_PATROL) guard=candidate;
            if (candidate->role==DOLL_ROLE_PATROL) break;
        }
        camp->guard_owner=guard ? guard->id : 0;camp->guard_day=day;
        if (!guard) return;
    }
    if (!guard->physiology_rest && guard->energy>=qlcg_doll_resident_profile(guard)->base.rest_threshold) return;
    QlcgDollLifeResident *cover=NULL;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *candidate=camp->residents+i;
        if ((camp->active_slots&(1u<<i)) && candidate!=guard && !candidate->controlled && !candidate->placed &&
            candidate->role!=DOLL_ROLE_PRIEST && !qlcg_doll_work_blocked(candidate) &&
            qlcg_doll_adult(candidate) && candidate->task==DOLL_LIFE_ROUTINE && candidate->energy>=420 &&
            (!cover || candidate->energy>cover->energy)) cover=candidate;
    }
    if (!cover) return;
    if (camp->chair_owner==guard->id) camp->chair_owner=0;
    qlcg_life_start_task(guard,DOLL_LIFE_REST,DOLL_LIFE_TIRED,DOLL_LIFE_HOME,time.minute+75);
    int shift_end=(time.clock<360?360:1800)-time.clock;
    qlcg_life_start_task(cover,DOLL_LIFE_SHIFT,DOLL_LIFE_COVER,DOLL_LIFE_WATCH_POST,time.minute+shift_end);
    camp->guard_owner=cover->id;
    camp->shifts++;
}

bool qlcg_life_local_position(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,float *x,float *z) {
    if (!r->placed) {*x=r->x;*z=r->z;return true;}
    if (r->plane_x!=w->opt.plane_x || r->plane_z!=w->opt.plane_z) return false;
    *x=r->wx-f->wx;*z=r->wz-f->wz;
    *x=qlcg_world_dx_f(w,*x);
    return true;
}

bool qlcg_life_owns_position(const MacroWorld *w,const TerritoryFaction *f,float x,float z) {
    QlcgCivTerritory land;
    return isfinite(x) && isfinite(z) &&
        qlcg_civ_territory_at(w,(int)floorf(x/CHUNK_SIZE),(int)floorf(z/CHUNK_SIZE),&land) &&
        land.type && land.owner==w && land.faction==f;
}

void qlcg_life_priest_step(MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                       QlcgDollLifeResident *priest,LifeTime time) {
    const TerritoryFaction *f=layout->camp.faction;
    QlcgDollLifeResident *patient=NULL;
    float nearest=INFINITY,goal_x=0,goal_z=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        bool attending=priest->aid_target==r->id;
        if (r==priest || r->will>=(attending?DOLL_PRIEST_AID_END:900)) continue;
        float x,z;
        if (!qlcg_life_local_position(w,f,r,&x,&z)) continue;
        float distance=hypotf(x-priest->x,z-priest->z);
        if (distance>DOLL_PRIEST_SCAN_M || (!attending && distance>=nearest)) continue;
        if (r->indoor && !r->placed) {
            if (layout->nav && r->home_slot>=0 && r->home_slot<layout->nav->slot_count) {
                x=layout->nav->slots[r->home_slot].entry_x;z=layout->nav->slots[r->home_slot].entry_z;
            } else if (r->home<layout->camp.part_count) qlcg_life_home_door(layout,r->home,&x,&z);
        }
        patient=r;nearest=distance;goal_x=x;goal_z=z;
        if (attending) break;
    }
    if (!patient) {
        qlcg_life_routine(priest);
        QlcgDollSample sample;
        if (qlcg_doll_sample_resident(&layout->camp,priest->slot,priest->role,priest->id,time.minute*60000.,time.offset,&sample))
            qlcg_life_act_routine(layout,camp,priest,&sample,time,false);
        return;
    }
    bool continuing=priest->task==DOLL_LIFE_MINISTER && priest->aid_target==patient->id && !priest->moving;
    int64_t previous=priest->until_minute?priest->until_minute:camp->last_minute;
    priest->until_minute=time.minute;
    priest->task=DOLL_LIFE_MINISTER;priest->reason=DOLL_LIFE_LOW_WILL;priest->target=DOLL_LIFE_RESIDENT;
    priest->aid_target=patient->id;
    float dx=goal_x-priest->x,dz=goal_z-priest->z,d=hypotf(dx,dz);
    if (d>DOLL_PRIEST_REACH_M || priest->indoor) {
        float margin=d>1?1/d:0;
        qlcg_life_walk_to(layout,priest,goal_x-dx*margin,goal_z-dz*margin,atan2f(dx,dz));
        priest->routine_state=DOLL_STATE_WALK;
        return;
    }
    priest->moving=false;priest->yaw=atan2f(dx,dz);priest->routine_state=DOLL_STATE_SIGNAL;
    if (continuing) {
        int minutes=(int)fmin(QLCG_LIFE_NEED_MAX,fmax(0,(double)(time.minute-previous)));
        patient->will=(uint16_t)qlcg_clampi(patient->will+4*minutes,0,DOLL_PRIEST_AID_END);
        int drop=4*minutes;
        patient->will_shock=(uint16_t)(patient->will_shock>drop?patient->will_shock-drop:0);
        if (patient->will>=DOLL_PRIEST_AID_END) {
            if (minutes>0 && qlcg_doll_named(priest) && qlcg_doll_social_take_turn(priest,time.utc_day))
                qlcg_doll_reputation_award(w,camp->faction_id,priest,w,patient,DOLL_AID_PERSON,time.minute);
            qlcg_life_routine(priest);
        }
    }
}

static bool policy_mobile(const QlcgDollLifeResident *r) {
    return !r->controlled && !r->placed && r->durability>0 && !r->combat.unconscious && !r->cave_mode &&
           !r->following_player && !r->battle_opponent.id && !qlcg_doll_work_blocked(r) &&
           r->energy>=220 && !r->physiology_rest && r->task!=DOLL_LIFE_REST && r->task!=DOLL_LIFE_MEAL;
}

static bool prayer_body(const QlcgDollLifeResident *r) {
    return policy_mobile(r) && r->age_days>=.45*QLCG_DOLL_YEAR_DAYS;
}

bool qlcg_life_coarse_prayer_body(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    return r->tier_ready && (r->sim_tier==DOLL_TIER_T6 || r->sim_tier==DOLL_TIER_T7) && prayer_body(r) &&
        !inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player);
}

int qlcg_life_prayer_batch_start(const QlcgDollLifeResident *r) {
    return PRAYER_START+(r->slot/QLCG_ALTAR_CAPACITY)*PRAYER_MINUTES;
}

bool qlcg_life_sample_coarse_prayer(const MacroWorld *w,const TerritoryFaction *f,const LifeLayout *layout,
                                 QlcgDollLifeResident *r,LifeTime time) {
    int start=qlcg_life_prayer_batch_start(r);
    if (!(layout->policies&QLCG_FACTION_POLICY_PRAYER) || !layout->camp.has_altar || time.clock<PRAYER_START ||
        time.clock>=start+PRAYER_MINUTES || (r->prayer.completed && r->prayer.day==time.day) ||
        !qlcg_life_coarse_prayer_body(w,f,r)) return false;
    r->moving=false;r->routine_state=DOLL_STATE_IDLE;
    if (time.clock>=start) {
        r->x=layout->camp.priest_center[0];r->z=layout->camp.priest_center[1];
        r->indoor=false;r->prayer.sampled=true;
    }
    return true;
}

static bool prayed_today(const QlcgDollLifeResident *r,LifeTime time) {
    return r->prayer.completed && r->prayer.day==time.day;
}

void qlcg_life_finish_prayer(QlcgDollLifeResident *r,int32_t day) {
    r->prayer.completed=true;r->prayer.day=day;
}

void qlcg_life_leave_prayer(const LifeLayout *layout,QlcgDollLifeResident *r) {
    if (!r->prayer.place) return;
    if (layout) qlcg_camp_nav_release_slot(layout->nav,qlcg_life_prayer_altar_slot(layout),r->id);
    r->prayer.place=0;r->prayer.arrived=false;
    if (!r->controlled && !r->placed) stop_policy_walk(r);
}

static uint8_t reserve_prayer_place(const LifeLayout *layout,const QlcgDollLifeCamp *camp,QlcgDollLifeResident *r) {
    unsigned reserved=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *other=camp->residents+i;
        if (other->prayer.place && !other->placed && !other->controlled &&
            (!layout->tiered || other->sim_tier<=DOLL_TIER_T5)) reserved|=1u<<(other->prayer.place-1);
    }
    int altar=qlcg_life_prayer_altar_slot(layout);
    for (int i=0;i<QLCG_ALTAR_CAPACITY;i++) if (!(reserved&(1u<<i)))
        return (altar<0 || qlcg_camp_nav_mark_used(layout->nav,altar,r->id))?(uint8_t)(i+1):0;
    return 0;
}

bool qlcg_life_morning_prayer(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                           const LifeLayout *layout,QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (!(layout->policies&QLCG_FACTION_POLICY_PRAYER) || !layout->camp.has_altar || camp->tier!=DOLL_LIFE_NEAR ||
        time.clock<PRAYER_START || time.clock>=PRAYER_END || prayed_today(r,time) ||
        (r->prayer.blocked && r->prayer.blocked_day==time.day) || !prayer_body(r) ||
        (r->role!=DOLL_ROLE_PRIEST && qlcg_doll_adult(r) &&
         qlcg_life_ration_due(r,qlcg_doll_resident_profile(r),time,ration)) ||
        (camp->cave_storm && !qlcg_life_resident_has_room(layout,r)) || !qlcg_life_owns_position(w,f,f->wx+r->x,f->wz+r->z)) {
        qlcg_life_leave_prayer(layout,r);
        return false;
    }
    if (!r->prayer.place) {
        if (camp->chair_owner==r->id) camp->chair_owner=0;
        qlcg_life_routine(r);
        stop_policy_walk(r);
        r->routine_state=DOLL_STATE_IDLE;
        r->prayer.place=reserve_prayer_place(layout,camp,r);
        if (!r->prayer.place) return true;
        r->prayer.until_minute=time.minute+PRAYER_WALK_LIMIT;
    }
    float ax=layout->camp.priest_center[0],az=layout->camp.priest_center[1];
    float x=ax+(r->prayer.place==1?-.55f:.55f),z=az;
    if (!qlcg_lot_on_altar(w,f,x,z)) x=ax;
    if (r->prayer.arrived && (r->indoor || !qlcg_dist_within(x-r->x,z-r->z,.45f,true) ||
                             r->prayer.until_minute-time.minute>PRAYER_MINUTES)) {
        r->prayer.arrived=false;r->prayer.until_minute=time.minute+PRAYER_WALK_LIMIT;
    }
    if (r->prayer.arrived && time.minute>=r->prayer.until_minute) {
        qlcg_life_finish_prayer(r,time.day);
        qlcg_life_leave_prayer(layout,r);
        return false;
    }
    if (!r->prayer.arrived && time.minute>=r->prayer.until_minute) {
        r->prayer.blocked=true;r->prayer.blocked_day=time.day;
        qlcg_life_leave_prayer(layout,r);
        return false;
    }
    if (!r->prayer.arrived && qlcg_life_walk_to(layout,r,x,z,atan2f(ax-x,az-z)) &&
        qlcg_lot_on_altar(w,f,r->x,r->z)) {
        r->prayer.arrived=true;r->prayer.until_minute=time.minute+PRAYER_MINUTES;
    }
    r->routine_state=r->prayer.arrived?DOLL_STATE_IDLE:DOLL_STATE_WALK;
    return true;
}

static bool enclosure_loaded(const MacroWorld *w,const QlcgDollViewScope *scope,float x,float z) {
    const RegionData *region=scope->region;
    float wx=scope->cam_x+qlcg_camp_wrap_dx(w,x-scope->cam_x);
    return region && isfinite(wx) && isfinite(z) &&
        qlcg_region_chunk_at(region,wx-region->center_x,z-region->center_z,NULL,NULL);
}

static const TerritoryFaction *enclosure_owner(const MacroWorld *w,const QlcgDollViewScope *scope,
                                                const MacroWorld *home,int faction,const QlcgDollLifeResident *r,
                                                float *x,float *z) {
    if (!r || r->durability<=0 || r->indoor || r->cave_feet || (!r->placed && r->needs_placement) ||
        qlcg_life_encounter_position(home,faction,r,x,z)!=w || !enclosure_loaded(w,scope,*x,*z)) return NULL;
    QlcgCivTerritory land;
    if (!qlcg_civ_territory_at(w,(int)floorf(*x/CHUNK_SIZE),(int)floorf(*z/CHUNK_SIZE),&land) ||
        !land.type || land.owner!=w || !(qlcg_faction_policy_effective(w,land.faction)&QLCG_FACTION_POLICY_EXCLUSION) ||
        (faction>=0 && qlcg_polity_friendly(w,w,land.faction,home,home->factions+faction))) return NULL;
    return land.faction;
}

static const TerritoryFaction *enclosure_target_owner(const MacroWorld *w,const QlcgDollViewScope *scope,
                                                       QlcgDollRef ref,float *x,float *z) {
    MacroWorld *home=NULL;
    int faction=-1;
    const QlcgDollLifeResident *resident=qlcg_doll_resolve(w,ref,&home,&faction);
    return enclosure_owner(w,scope,home,faction,resident,x,z);
}

static bool enclosure_resident(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    return r->tier_ready && r->sim_tier<=DOLL_TIER_T5 && !r->needs_placement && !r->indoor &&
        policy_mobile(r) && qlcg_doll_adult(r) &&
        !inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player);
}

static bool enclosure_stand(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollViewScope *scope,
                            float x,float z,unsigned side,float *gx,float *gz) {
    static const float offsets[ENCLOSURE_SIDES][2]={{0,-2.f},{1.732f,1.f},{-1.732f,1.f}};
    *gx=x+offsets[side][0];*gz=z+offsets[side][1];
    return qlcg_life_owns_position(w,f,*gx,*gz) && enclosure_loaded(w,scope,*gx,*gz);
}

static void assign_enclosure(const MacroWorld *w,const QlcgDollViewScope *scope,QlcgDollRef target,
                             const MacroWorld *home,int faction,const QlcgDollLifeResident *resident) {
    float x,z;
    const TerritoryFaction *f=enclosure_owner(w,scope,home,faction,resident,&x,&z);
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    if (!camp) return;
    uint32_t available=0;
    unsigned taken=0;
    uint32_t active=camp->active_slots&~qlcg_doll_away(camp);
    for (uint32_t slots=active;slots;slots&=slots-1) {
        unsigned i=qlcg_ctz32(slots);
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->enclosure_target.id) {
            if (qlcg_doll_ref_equal(&r->enclosure_target,&target)) taken|=1u<<r->enclosure_side;
            continue;
        }
        float wx=f->wx+r->x,wz=f->wz+r->z;
        if (enclosure_resident(w,f,r) && qlcg_dist_within(qlcg_camp_wrap_dx(w,wx-x),wz-z,ENCLOSURE_RANGE,true) &&
            enclosure_loaded(w,scope,wx,wz) && qlcg_life_owns_position(w,f,wx,wz)) available|=1u<<i;
    }
    for (unsigned side=0;available && side<ENCLOSURE_SIDES;side++) {
        float gx,gz;
        if ((taken&(1u<<side)) || !enclosure_stand(w,f,scope,x,z,side,&gx,&gz)) continue;
        float distance=INFINITY;
        int chosen=-1;
        for (uint32_t slots=available;slots;slots&=slots-1) {
            unsigned i=qlcg_ctz32(slots);
            QlcgDollLifeResident *r=camp->residents+i;
            float dx=qlcg_camp_wrap_dx(w,f->wx+r->x-gx),dz=f->wz+r->z-gz;
            if (qlcg_dist_within(dx,dz,distance,false)) {chosen=i;distance=hypotf(dx,dz);}
        }
        if (chosen<0) continue;
        camp->residents[chosen].enclosure_target=target;
        camp->residents[chosen].enclosure_side=(uint8_t)side;
        available&=~(1u<<chosen);
    }
}

void qlcg_life_find_enclosures(MacroWorld *w,const QlcgDollViewScope *scope,struct QlcgDollLife *state,
                            bool classified,double deadline) {
    if (!state->enclosure_enabled || !scope->active || !scope->region || !state->candidate_count ||
        state->real_seconds<state->enclosure_at || qlcg_now_ms()>=deadline) return;
    state->enclosure_at=state->real_seconds+.25;
    size_t count=state->candidate_count,at=state->enclosure_cursor%count;
    for (size_t checked=0;checked<count && qlcg_now_ms()<deadline;checked++) {
        const QlcgDollTierCandidate *candidate=state->candidates+at;
        if (candidate->loaded) {
            QlcgDollRef ref=candidate->ref;
            MacroWorld *home=w;
            int faction=(int)ref.faction_hint-1;
            const QlcgDollLifeResident *resident;
            if (classified && ref.plane_x==w->opt.plane_x && ref.plane_z==w->opt.plane_z &&
                candidate->resident->id==ref.id &&
                (ref.camp_uid[0]?(faction>=0 && faction<w->faction_count && w->factions[faction].active &&
                  !strcmp(w->factions[faction].uid,ref.camp_uid)):faction==-1)) {
                resident=candidate->resident;
            } else resident=qlcg_doll_resolve(w,ref,&home,&faction);
            assign_enclosure(w,scope,ref,home,faction,resident);
        }
        if (++at==count) at=0;
    }
    state->enclosure_cursor=at;
}

void qlcg_life_leave_enclosure(QlcgDollLifeResident *r) {
    if (!r->enclosure_target.id) return;
    r->enclosure_target=(QlcgDollRef){0};
    if (!r->controlled && !r->placed) stop_policy_walk(r);
}

bool qlcg_life_enclosure_step(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                           const QlcgDollViewScope *scope,QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (!r->enclosure_target.id) return false;
    float x,z,gx,gz;
    float wx=f->wx+r->x,wz=f->wz+r->z;
    if (r->enclosure_side>=ENCLOSURE_SIDES || !(layout->policies&QLCG_FACTION_POLICY_EXCLUSION) ||
        !enclosure_resident(w,f,r) || qlcg_life_ration_due(r,qlcg_doll_resident_profile(r),time,ration) || !qlcg_life_owns_position(w,f,wx,wz) ||
        enclosure_target_owner(w,scope,r->enclosure_target,&x,&z)!=f ||
        !qlcg_dist_within(qlcg_camp_wrap_dx(w,wx-x),wz-z,ENCLOSURE_RANGE,true) ||
        !enclosure_stand(w,f,scope,x,z,r->enclosure_side,&gx,&gz)) {
        qlcg_life_leave_enclosure(r);
        return false;
    }
    qlcg_life_leave_prayer(layout,r);
    if (r->task!=DOLL_LIFE_ROUTINE && r->task!=DOLL_LIFE_SHIFT) {
        if (camp->chair_owner==r->id) camp->chair_owner=0;
        qlcg_life_routine(r);
    }
    bool arrived=qlcg_life_walk_to(layout,r,qlcg_camp_wrap_dx(w,gx-f->wx),gz-f->wz,atan2f(x-gx,z-gz));
    r->routine_state=arrived?DOLL_STATE_IDLE:DOLL_STATE_WALK;
    return true;
}
