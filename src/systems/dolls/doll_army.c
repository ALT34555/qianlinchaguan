#include "doll_army.h"
#include "doll_caravan.h"
#include "doll_social.h"
#include "systems/world/model/buildings/editor_buildings.h"
#include "systems/world/world_claims.h"
#include "systems/world/world_civ_internal.h"
#include "systems/world/world_town.h"
#include "systems/world/world_governance.h"
#include "systems/world/world_infinite.h"
#include "systems/world/world_lot.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MARCH_MINUTES=30, CAMP_MINUTES=120, CONTEST_MINUTES=5, DAILY_RATION=4 };

static const TerritoryFaction *faction_at(const MacroWorld *w,int id) {
    return w && (unsigned)id<(unsigned)w->faction_count && w->factions[id].active?w->factions+id:NULL;
}

static const TerritoryFaction *target_owner(const MacroWorld *w,int x,int z) {
    QlcgCivTerritory claim;
    if (qlcg_civ_territory_at(w,x,z,&claim) && claim.owner==w) return claim.faction;
    return faction_at(w,qlcg_district_owner(w,x,z));
}

static bool center_at(const MacroWorld *w,int x,int z) {
    QlcgCommunityCenter site;
    return qlcg_community_center_get(w,x,z,&site);
}

static bool target_geometry(const MacroWorld *w,int cx,int cz,bool center) {
    if (!qlcg_claims_land(w,cx,cz)) return false;
    if (center) return center_at(w,cx,cz);
    QlcgCivTerritory claim;
    return !qlcg_civ_territory_at(w,cx,cz,&claim) || claim.type!=QLCG_CENTER_CHUNK;
}

bool qlcg_army_target(const MacroWorld *w,int faction,int x,int z,bool center) {
    const TerritoryFaction *f=faction_at(w,faction);
    if (!qlcg_faction_has_territory(f) || !w->opt.artificial_enabled || !qlcg_claims_canonical(w,&x,z) ||
        qlcg_main_flag_at(w,x,z,NULL) || !target_geometry(w,x,z,center)) return false;
    const TerritoryFaction *other=target_owner(w,x,z);
    if (!other) return !center;
    return other!=f && qlcg_polity_relation(w,f,w,other).status!=POLITY_ALLIED;
}

static const TerritoryFaction *expedition_host(const MacroWorld *w,const QlcgArmy *army) {
    return army->exile?qlcg_polity_find_faction(w,army->host):faction_at(w,army->faction);
}

static bool camp_allowed(const MacroWorld *w,const QlcgArmy *army,int x,int z) {
    const TerritoryFaction *host=expedition_host(w,army);
    if (army->exile) {
        if (!host) return !target_owner(w,x,z);
        return qlcg_territory_allows_camp(w,x,z,host->id);
    }
    return qlcg_territory_allows_army_camp(w,x,z,w,host);
}

void qlcg_army_remove_camp(MacroWorld *w,uint32_t id) {
    QlcgLotEntry **link=&w->caravan_sites;
    while (*link && (*link)->expedition!=id) link=&(*link)->next;
    if (*link) {
        QlcgLotEntry *site=*link;
        *link=site->next;
        free(site->lot.parts);free(site);
        w->caravan_revision++;
    }
}

bool qlcg_army_restore_camp(MacroWorld *w,const QlcgArmy *army) {
    if (!qlcg_lot_tent_for(army->tent,!army->exile) ||
        !qlcg_camp_footprint(w,army->cx,army->cz,army->faction,army->tent,army->id) ||
        !camp_allowed(w,army,army->cx,army->cz)) return false;
    for (const QlcgLotEntry *site=w->caravan_sites;site;site=site->next)
        if (site->expedition==army->id) return true;
    QlcgLotEntry *site=calloc(1,sizeof(*site));
    if (!site) return false;
    uint32_t seed=qlcg_hash_u32(w->opt.seed^army->id);
    if (!qlcg_lot_preset(&site->lot,army->tent,seed,(seed>>16)%4)) {
        free(site);return false;
    }
    site->expedition=army->id;
    site->cx=army->cx;site->cz=army->cz;site->faction=army->faction;
    const TerritoryFaction *host=expedition_host(w,army);
    if (army->exile && host) site->faction=host->id;
    site->lot.flag_phase=QLCG_FLAG_BARE;
    site->lot.flag_x=qlcg_lot_tent_half(army->tent)+1;
    site->lot.revision=++w->caravan_revision;
    site->next=w->caravan_sites;w->caravan_sites=site;
    return true;
}

static bool plan_step(const MacroWorld *w,QlcgArmy *army,int x,int z,int64_t at) {
    QlcgCaravan route={.cx=army->cx,.cz=army->cz,.goal_x=x,.goal_z=z,
        .seed=qlcg_hash_u32(w->opt.seed^army->id),.home_faction=army->faction};
    if (!qlcg_caravan_surface_route(w,&route) || !route.length || route.directions[0]>=4) return false;
    const int *dir=qlcg_claim_directions[route.directions[0]];
    army->next_x=army->cx+dir[0];army->next_z=army->cz+dir[1];
    if (!qlcg_claims_canonical(w,&army->next_x,army->next_z)) return false;
    army->leg_start=at;army->next_minute=at+MARCH_MINUTES;
    army->moving=true;
    return true;
}

static bool fight_ready(const QlcgDollLifeResident *r) {
    return r && r->durability>0 && !r->combat.unconscious && qlcg_doll_adult(r) && !r->cave_feet;
}

static int count_members(uint32_t mask) {
    int count=0;
    for (;mask;mask&=mask-1) count++;
    return count;
}

static bool has_item(const Inventory *bag,InventoryItem item) {
    InventoryChoice choices[INV_ITEM_COUNT];
    inventory_choices(bag,choices);
    return choices[item].count>0;
}

static void take_item(Inventory *bag,InventoryItem item) {
    InventoryChoice choices[INV_ITEM_COUNT];
    inventory_choices(bag,choices);
    if (choices[item].count) inventory_discard(bag,choices[item].first);
}

static void revoke(MacroWorld *w,QlcgDollLifeResident *r) {
    if (!r) return;
    Inventory *bag=qlcg_doll_social_inventory(w,r);
    take_item(bag,INV_ITEM_TIGER_TALLY);
    take_item(bag,INV_ITEM_SCEPTER);
    if (bag!=&r->inventory) r->inventory=*bag;
}

static QlcgDollLifeCamp *army_roster(const MacroWorld *w,const QlcgArmy *army) {
    return (QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,army->faction);
}

static bool knows_authority(MacroWorld *w,const QlcgArmy *army,bool charter) {
    QlcgDollLifeResident *r=qlcg_doll_member(w,army->faction,army->leader);
    if (!r || r->durability<=0) return false;
    const Inventory *bag=qlcg_doll_social_inventory(w,r);
    return has_item(bag,INV_ITEM_TIGER_TALLY) && (!charter || (army->charter && has_item(bag,INV_ITEM_SCEPTER)));
}

static void insert(MacroWorld *w,QlcgArmy *army) {
    QlcgArmy **link=&w->armies;
    while (*link) link=&(*link)->next;
    *link=army;
    w->army_serial=army->id;
}

static const QlcgDollType *member_type(const QlcgArmy *a,uint32_t id) {
    if (a->exile)
        return qlcg_doll_profession(DOLL_PROFESSION_CARAVAN,a->profession_degree,DOLL_ROLE_CARAVAN_LEAD,9,id);
    unsigned rank=0;
    if (id==a->leader) rank=3;
    else if (id==a->officers[0]) rank=1;
    else if (id==a->officers[1]) rank=2;
    return qlcg_doll_commission(a->profession_degree,rank,id);
}

const QlcgDollType *qlcg_army_member_type(const MacroWorld *w,int faction,const QlcgDollLifeResident *r) {
    if (!w || !r) return NULL;
    for (const QlcgArmy *a=w->armies;a;a=a->next) {
        if (a->phase==ARMY_DONE || a->faction!=faction) continue;
        if (a->exile?a->leader==r->id:r->slot<QLCG_LIFE_RESIDENTS && (a->members&(1u<<r->slot)))
            return member_type(a,r->id);
    }
    return NULL;
}

static void place_person(MacroWorld *w,const QlcgArmy *army,QlcgDollLifeResident *r,int rank,int64_t minute) {
    if (!r || r->controlled) return;
    float x=(army->cx+.5f)*CHUNK_SIZE,z=(army->cz+.5f)*CHUNK_SIZE;
    float dx=0,dz=0;
    if (army->moving) {
        float t=qlcg_clampf((float)(minute-army->leg_start)/(float)(army->next_minute-army->leg_start),0,1);
        dx=(float)(army->next_x-army->cx)*CHUNK_SIZE;
        if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
        dz=(float)(army->next_z-army->cz)*CHUNK_SIZE;
        x+=dx*t;z+=dz*t;
    }
    const TerritoryFaction *f=faction_at(w,army->faction);
    const QlcgDollType *type=member_type(army,r->id);
    QlcgDollAIResult pose={.x=rank%3*1.25f,.z=rank/3*1.3f,.yaw=dx||dz?atan2f(dx,dz):r->yaw,
        .state=army->moving?DOLL_STATE_WALK:DOLL_STATE_WATCH,.moving=army->moving};
    if (army->phase==ARMY_CAMPED && !r->combat.unconscious && !r->battle_opponent.id && r->durability>0)
        qlcg_doll_expedition_pose(w,expedition_host(w,army),type,r->id,minute*60000.,x,
            qlcg_lot_tent_half(army->tent)+2,(unsigned)rank+army->id,&pose);
    x+=pose.x;z+=pose.z;
    if (!qlcg_world_flat(w) && w->circumference>0) x=remainderf(x,w->circumference);
    r->wx=x;r->wz=z;
    if (f) {r->x=x-f->wx;r->z=z-f->wz;}
    r->plane_x=w->opt.plane_x;r->plane_z=w->opt.plane_z;
    r->eye_y=(w->height?qlcg_sample_macro_height(w,x,z):0)+qlcg_doll_body_height(qlcg_doll_body(r,type))*.94f;
    r->yaw=pose.yaw;r->moving=pose.moving;
    r->routine_state=(uint8_t)pose.state;r->routine_motion=pose.motion;
    r->indoor=false;r->cave_feet=false;r->travelled=true;
}

static void position(MacroWorld *w,const QlcgArmy *army,int64_t minute) {
    if (army->exile) {
        place_person(w,army,qlcg_doll_member(w,-1,army->leader),0,minute);
        return;
    }
    const QlcgDollLifeCamp *camp=army_roster(w,army);
    if (!camp) return;
    int rank=1;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=(QlcgDollLifeResident *)camp->residents+i;
        place_person(w,army,r,r->id==army->leader?0:rank++,minute);
    }
}

QlcgArmyDispatch qlcg_army_send(MacroWorld *w,int faction,int x,int z,bool center,int tent,int food,bool charter) {
    if (!w || !qlcg_army_target(w,faction,x,z,center) || !qlcg_claims_canonical(w,&x,z) ||
        tent<0 || tent>UINT8_MAX || !qlcg_lot_tent_for(tent,true) || w->army_serial==UINT32_MAX) return ARMY_INVALID;
    TerritoryFaction *f=w->factions+faction;
    const TerritoryFaction *other=target_owner(w,x,z);
    QlcgPolityStatus relation=other?qlcg_polity_relation(w,f,w,other).status:POLITY_NEUTRAL;
    const int day=qlcg_doll_game_day(w->life_minute);
    bool declare=other && relation!=POLITY_AT_WAR;
    if (declare && !qlcg_gov_declaration_ready(w,f,w,other,day)) return ARMY_NO_AUTHORITY;
    QlcgArmy trial={.id=w->army_serial+1,.faction=faction,.cx=f->cx,.cz=f->cz,
        .target_x=x,.target_z=z,.center=center,.charter=charter,.tent=(uint8_t)tent,.fed_day=day-1,
        .profession_degree=(uint8_t)qlcg_governance_unlocked(w,f)};
    if (other) memcpy(trial.owner,other->uid,sizeof(trial.owner));
    if (!plan_step(w,&trial,x,z,w->life_minute)) return ARMY_NO_ROUTE;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,faction,w->life_minute*60000.);
    if (!camp) return ARMY_SHORT_ON_PEOPLE;
    int candidates[QLCG_LIFE_RESIDENTS],count=0;
    uint32_t free_slots=camp->active_slots&~qlcg_doll_away(camp);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!(free_slots&(1u<<i)) || r->id==f->leader_id || r->controlled || r->placed || r->cave_mode ||
            r->role==DOLL_ROLE_PRIEST || r->battle_opponent.id || !fight_ready(r) || qlcg_doll_work_blocked(r)) continue;
        int at=count++;
        while (at>0 && camp->residents[candidates[at-1]].id>r->id) {
            candidates[at]=candidates[at-1];at--;
        }
        candidates[at]=i;
    }
    if (count<2) return ARMY_SHORT_ON_PEOPLE;
    int leader=-1;
    Inventory bag={0};
    for (int i=0;i<count;i++) {
        QlcgDollLifeResident *r=camp->residents+candidates[i];
        Inventory proposed=r->inventory;
        if (has_item(&proposed,INV_ITEM_TIGER_TALLY) || has_item(&proposed,INV_ITEM_SCEPTER) ||
            !inventory_add(&proposed,INV_ITEM_TIGER_TALLY) ||
            (charter && !inventory_add(&proposed,INV_ITEM_SCEPTER))) continue;
        leader=candidates[i];bag=proposed;
        if (r->role==DOLL_ROLE_PATROL) break;
    }
    if (leader<0) return ARMY_SHORT_ON_PEOPLE;
    trial.leader=camp->residents[leader].id;
    trial.members=1u<<leader;
    int size=count>=7?4:count>=5?3:2;
    int assigned=1;
    for (int i=0;assigned<size;i++) {
        int slot=candidates[i];
        if (slot==leader) continue;
        trial.members|=1u<<slot;
        if (assigned<size-1) trial.officers[assigned-1]=camp->residents[slot].id;
        assigned++;
    }
    CivHousehold *stocks=qlcg_civ_household_mut(w,f);
    if (!stocks) return ARMY_SHORT_ON_FOOD;
    if (!food) {
        int distance=abs(x-f->cx)+abs(z-f->cz);
        if (!qlcg_world_flat(w) && w->equator_chunks>0)
            distance=(int)fabs(remainder((double)x-f->cx,w->equator_chunks))+abs(z-f->cz);
        food=(3+distance/14)*DAILY_RATION*size;
    }
    if (food<DAILY_RATION*size || food>stocks->food) return ARMY_SHORT_ON_FOOD;
    QlcgArmy *army=malloc(sizeof(*army));
    if (!army) return ARMY_INVALID;
    *army=trial;
    uint32_t indexed=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&(1u<<i)) {
        if (!qlcg_doll_index(w,qlcg_doll_ref(w,faction,camp->residents[i].id),true)) break;
        indexed|=1u<<i;
    }
    bool paid=indexed==army->members && qlcg_civ_food_transfer(w,f,&army->food,food);
    if (!paid || (declare && !qlcg_polity_event_at(w,qlcg_polity_faction_ref(w,f),
            qlcg_polity_faction_ref(w,other),POLITY_DECLARE_WAR,day))) {
        if (paid) qlcg_civ_food_transfer(w,f,&army->food,-food);
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (indexed&(1u<<i))
            qlcg_doll_index(w,qlcg_doll_ref(w,faction,camp->residents[i].id),false);
        free(army);
        return paid?ARMY_NO_AUTHORITY:ARMY_INVALID;
    }
    camp->residents[leader].inventory=bag;
    camp->army_members|=army->members;camp->revision++;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        r->placed=true;r->work_lease=-1;r->moving=true;
        r->self_meal=0;r->task=DOLL_LIFE_ROUTINE;r->seat_slot=-1;
        w->placed_count++;
    }
    insert(w,army);position(w,army,w->life_minute);
    qlcg_civ_economy_invalidate_farms(w,false);
    return ARMY_SENT;
}

QlcgArmyDispatch qlcg_army_dispatch(MacroWorld *w,QlcgDollRef actor,int x,int z,bool center,int tent,int food,bool charter) {
    const TerritoryFaction *f=qlcg_polity_find_faction(w,actor.camp_uid);
    if (!f || !qlcg_governance_player(w,f) || !qlcg_doll_ref_equal(&actor,&w->active_host)) return ARMY_NO_AUTHORITY;
    MacroWorld *home=NULL;
    QlcgDollLifeResident *r=qlcg_doll_resolve(w,actor,&home,NULL);
    if (home!=w || !r || !r->controlled || qlcg_doll_work_blocked(r)) return ARMY_NO_AUTHORITY;
    return qlcg_army_send(w,f->id,x,z,center,tent,food,charter);
}

static void disengage(MacroWorld *w,int faction,QlcgDollLifeResident *resident) {
    QlcgDollRef own=qlcg_doll_ref(w,faction,resident->id);
    QlcgDollLifeResident *enemy=qlcg_doll_resolve(w,resident->battle_opponent,NULL,NULL);
    if (enemy && qlcg_doll_ref_equal(&own,&enemy->battle_opponent)) enemy->battle_opponent=(QlcgDollRef){0};
    resident->battle_opponent=(QlcgDollRef){0};
}

static void disengage_army(MacroWorld *w,QlcgArmy *army) {
    QlcgDollLifeCamp *camp=army_roster(w,army);
    if (!camp) return;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&camp->active_slots&(1u<<i))
        disengage(w,army->faction,camp->residents+i);
}

void qlcg_army_return(MacroWorld *w,QlcgArmy *army,int64_t minute) {
    qlcg_army_remove_camp(w,army->id);
    disengage_army(w,army);
    army->phase=ARMY_RETURNING;army->returning=true;
    army->moving=false;army->next_minute=minute;army->retries=0;
}

void qlcg_army_finish(MacroWorld *w,QlcgArmy *army,int recipient) {
    if (army->phase==ARMY_DONE) return;
    qlcg_army_remove_camp(w,army->id);
    if (!army->exile) {
        QlcgDollLifeCamp *camp=army_roster(w,army);
        if (camp) {
            disengage_army(w,army);
            revoke(w,qlcg_doll_member(w,army->faction,army->leader));
            for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&camp->active_slots&(1u<<i)) {
                QlcgDollLifeResident *r=camp->residents+i;
                if (r->controlled) continue;
                qlcg_doll_unplace(w,w->factions+army->faction,r);
                r->moving=false;r->routine_state=DOLL_STATE_WATCH;
                r->x=4.f;r->z=i*.6f;
            }
            camp->army_members&=~army->members;camp->revision++;
            qlcg_civ_economy_invalidate_farms(w,false);
        }
        const TerritoryFaction *to=faction_at(w,recipient);
        if (to && army->food) qlcg_civ_economy_credit_harvest(w,to,army->food,0,0);
    }
    army->phase=ARMY_DONE;army->members=0;army->moving=false;army->food=0;
}

void qlcg_army_end_exile(MacroWorld *w,uint32_t resident) {
    for (QlcgArmy *a=w->armies;a;a=a->next)
        if (a->exile && a->leader==resident) qlcg_army_finish(w,a,-1);
}

void qlcg_army_stop_faction(MacroWorld *w,int faction,int recipient) {
    for (QlcgArmy *army=w->armies;army;army=army->next)
        if (army->faction==faction) qlcg_army_finish(w,army,recipient);
}

void qlcg_armies_remove_members(MacroWorld *w,int faction,uint32_t removed) {
    for (QlcgArmy *a=w->armies;a;a=a->next) {
        if (a->faction!=faction || !(a->members&removed) || a->phase==ARMY_DONE) continue;
        QlcgDollLifeCamp *camp=army_roster(w,a);
        if (camp) {
            for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (a->members&removed&(1u<<i)) {
                QlcgDollLifeResident *r=camp->residents+i;
                if (r->id==a->leader) revoke(w,r);
                for (int rank=0;rank<2;rank++) if (r->id==a->officers[rank]) a->officers[rank]=0;
            }
            camp->army_members&=~removed;
        }
        a->members&=~removed;
        if (!a->members) qlcg_army_finish(w,a,faction);
        else {
            const QlcgDollLifeResident *r=qlcg_doll_member(w,faction,a->leader);
            if (!r || !(a->members&(1u<<r->slot))) {
                a->leader=0;a->charter=false;
                qlcg_army_return(w,a,w->life_minute);
            }
        }
    }
}

static bool still_target(const MacroWorld *w,const QlcgArmy *army) {
    const TerritoryFaction *f=faction_at(w,army->faction);
    if (!f || !target_geometry(w,army->target_x,army->target_z,army->center)) return false;
    const TerritoryFaction *other=target_owner(w,army->target_x,army->target_z);
    if (!other) return !army->center && !army->owner[0];
    return other!=f && !strcmp(other->uid,army->owner) &&
        qlcg_polity_relation(w,f,w,other).status==POLITY_AT_WAR;
}

void qlcg_armies_revalidate(MacroWorld *w) {
    qlcg_caravans_revalidate(w);
    for (QlcgArmy *a=w->armies;a;a=a->next) {
        if (a->phase==ARMY_DONE) continue;
        if (!a->exile && !a->returning && !still_target(w,a)) {
            qlcg_army_return(w,a,w->life_minute);
        } else if (a->phase==ARMY_CAMPED && !camp_allowed(w,a,a->cx,a->cz)) {
            qlcg_army_remove_camp(w,a->id);
            a->phase=a->returning?ARMY_RETURNING:ARMY_MARCHING;
            a->next_minute=w->life_minute;
        }
    }
}

static bool on_target(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,int x,int z) {
    if ((!r->placed && !f) || r->cave_mode || r->indoor || (r->placed &&
        (r->plane_x!=w->opt.plane_x || r->plane_z!=w->opt.plane_z))) return false;
    double wx=r->placed?r->wx:f->wx+r->x,wz=r->placed?r->wz:f->wz+r->z;
    int cx=(int)floor(wx/CHUNK_SIZE),cz=(int)floor(wz/CHUNK_SIZE);
    return qlcg_claims_canonical(w,&cx,cz) && cx==x && cz==z;
}

static bool contest(MacroWorld *w,QlcgArmy *army,QlcgDollLifeCamp *camp,int64_t at) {
    const TerritoryFaction *f=faction_at(w,army->faction);
    const TerritoryFaction *other=target_owner(w,army->cx,army->cz);
    int defenders[QLCG_LIFE_RESIDENTS],count=0;
    if (other) {
        QlcgDollLifeCamp *garrison=qlcg_doll_roster(w,other->id,at*60000.);
        if (!garrison) return false;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
            QlcgDollLifeResident *r=garrison->residents+i;
            if (!(garrison->active_slots&(1u<<i)) || !fight_ready(r) ||
                !on_target(w,other,r,army->cx,army->cz)) continue;
            if (r->role!=DOLL_ROLE_PATROL && r->id!=garrison->guard_owner &&
                !(garrison->army_members&(1u<<i)) && !r->controlled) continue;
            int j=count++;
            while (j && garrison->residents[defenders[j-1]].id>r->id) {
                defenders[j]=defenders[j-1];j--;
            }
            defenders[j]=i;
        }
        if (count) qlcg_governance_contact(w,f,w,other,qlcg_doll_game_day(at),0);
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&camp->active_slots&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            QlcgDollRef own=qlcg_doll_ref(w,army->faction,r->id);
            QlcgDollLifeResident *opponent=qlcg_doll_resolve(w,r->battle_opponent,NULL,NULL);
            if (r->battle_opponent.id && (!fight_ready(opponent) ||
                !on_target(w,other,opponent,army->cx,army->cz) || !fight_ready(r))) disengage(w,army->faction,r);
            if (!fight_ready(r) || !on_target(w,f,r,army->cx,army->cz) || r->battle_opponent.id) continue;
            for (int j=0;j<count;j++) {
                QlcgDollLifeResident *defender=garrison->residents+defenders[j];
                if (defender->battle_opponent.id) continue;
                if (qlcg_doll_battle_begin(w,own,qlcg_doll_ref(w,other->id,defender->id),at*60000.)) break;
            }
        }
    }
    if (count) return false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (fight_ready(r) && on_target(w,f,r,army->cx,army->cz)) return true;
    }
    return false;
}

const QlcgArmy *qlcg_army_for_leader(const MacroWorld *w,QlcgDollRef actor) {
    if (!w || !actor.id || actor.plane_x!=w->opt.plane_x || actor.plane_z!=w->opt.plane_z) return NULL;
    const TerritoryFaction *f=qlcg_polity_find_faction(w,actor.camp_uid);
    if (!f) return NULL;
    for (const QlcgArmy *a=w->armies;a;a=a->next)
        if (a->leader==actor.id && a->faction==f->id && a->phase!=ARMY_DONE) return a;
    return NULL;
}

bool qlcg_army_camp_action(MacroWorld *w,uint32_t expedition,QlcgDollRef actor,bool pack) {
    if (!w || !expedition || !qlcg_doll_ref_equal(&actor,&w->active_host)) return false;
    for (QlcgArmy *a=w->armies;a;a=a->next) {
        if (a->id!=expedition || a->phase!=ARMY_CAMPED || a->leader!=actor.id) continue;
        QlcgDollRef leader=qlcg_doll_ref(w,a->faction,a->leader);
        if (!qlcg_doll_ref_equal(&actor,&leader)) return false;
        QlcgDollLifeResident *r=qlcg_doll_member(w,a->faction,a->leader);
        if (!r || !r->controlled || qlcg_doll_work_blocked(r)) return false;
        if (pack) {
            qlcg_army_remove_camp(w,expedition);
            a->phase=a->returning?ARMY_RETURNING:ARMY_MARCHING;
            a->next_minute=w->life_minute+(a->exile?MARCH_MINUTES:1);
        }
        return true;
    }
    return false;
}

bool qlcg_army_action(MacroWorld *w,QlcgDollRef actor,bool found) {
    QlcgArmy *army=(QlcgArmy *)qlcg_army_for_leader(w,actor);
    if (!army || !qlcg_doll_ref_equal(&actor,&w->active_host) ||
        army->phase!=ARMY_VICTORIOUS || !still_target(w,army) ||
        !knows_authority(w,army,found)) return false;
    QlcgDollLifeResident *r=qlcg_doll_member(w,army->faction,actor.id);
    if (!fight_ready(r) || !r->controlled || !on_target(w,w->factions+army->faction,r,army->cx,army->cz)) return false;
    if (found && !qlcg_army_can_found(w,army)) return false;
    QlcgDollLifeCamp *camp=army_roster(w,army);
    if (!camp || !contest(w,army,camp,w->life_minute)) return false;
    return qlcg_army_resolve_victory(w,army,found,w->life_minute);
}

QlcgArmy *qlcg_army_prepare_exile(MacroWorld *w,const TerritoryFaction *host,uint32_t id,int x,int z) {
    if (w->army_serial==UINT32_MAX) return NULL;
    QlcgArmy *army=calloc(1,sizeof(*army));
    if (!army) return NULL;
    *army=(QlcgArmy){.id=w->army_serial+1,.leader=id,.faction=-1,.cx=x,.cz=z,
        .target_x=x,.target_z=z,.exile=true,.tent=(uint8_t)qlcg_caravan_default_tent(id),
        .profession_degree=(uint8_t)qlcg_doll_profession_degree(host),.next_minute=w->life_minute+1};
    if (host) memcpy(army->host,host->uid,sizeof(army->host));
    return army;
}

void qlcg_army_publish_exile(MacroWorld *w,QlcgArmy *exile) {
    insert(w,exile);
}

static void exile_step(MacroWorld *w,QlcgArmy *army,int64_t at) {
    QlcgDollLifeResident *r=qlcg_doll_member(w,-1,army->leader);
    if (!r) {qlcg_army_finish(w,army,-1);return;}
    const TerritoryFaction *host=expedition_host(w,army);
    if (r->controlled) {
        if (army->phase==ARMY_CAMPED && (!camp_allowed(w,army,army->cx,army->cz) ||
            !on_target(w,host,r,army->cx,army->cz))) qlcg_army_remove_camp(w,army->id);
        if (r->plane_x==w->opt.plane_x && r->plane_z==w->opt.plane_z) {
            army->cx=(int)floorf(r->wx/CHUNK_SIZE);army->cz=(int)floorf(r->wz/CHUNK_SIZE);
            army->moving=false;
        }
    }
    if (host && army->cx==host->cx && army->cz==host->cz) {
        qlcg_doll_join_expedition_host(w,r,host->id);
        qlcg_army_finish(w,army,-1);return;
    }
    if (army->phase==ARMY_CAMPED) {
        if (!host && camp_allowed(w,army,army->cx,army->cz)) {army->next_minute=at+1440;return;}
        qlcg_army_remove_camp(w,army->id);army->phase=ARMY_MARCHING;
    }
    if ((army->steps>=3 || !host) && qlcg_army_restore_camp(w,army)) {
        army->phase=ARMY_CAMPED;army->steps=0;army->next_minute=at+(host?CAMP_MINUTES:1440);return;
    }
    if (r->controlled) {army->next_minute=at+15;return;}
    if (host && plan_step(w,army,host->cx,host->cz,at)) return;
    for (unsigned i=0;i<4;i++) {
        const int *dir=qlcg_claim_directions[(i+army->id)%4];
        int x=army->cx+dir[0],z=army->cz+dir[1];
        if (!qlcg_claims_canonical(w,&x,z) || !qlcg_caravan_passage(w,army->cx,army->cz,(i+army->id)%4,false)) continue;
        if (plan_step(w,army,x,z,at)) return;
    }
    army->next_minute=at+CAMP_MINUTES;
}

bool qlcg_army_travelling_independent(const MacroWorld *w,uint32_t resident) {
    for (const QlcgArmy *a=w->armies;a;a=a->next)
        if (a->exile && a->phase!=ARMY_DONE && a->leader==resident) return true;
    return false;
}

static void feed_party(QlcgArmy *army,QlcgDollLifeCamp *camp,int day) {
    if (day<=army->fed_day) return;
    army->fed_day=day;
    for (int i=0;i<QLCG_LIFE_RESIDENTS && army->food>=DAILY_RATION;i++) {
        if (!(army->members&camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        r->satiety=QLCG_LIFE_NEED_MAX;
        army->food-=DAILY_RATION;
    }
}

static void advance(MacroWorld *w,QlcgArmy *army,int64_t at) {
    if (army->moving) {
        army->cx=army->next_x;army->cz=army->next_z;army->moving=false;army->steps++;
        if (army->exile || army->returning || still_target(w,army)) position(w,army,at);
    }
    if (army->exile) {exile_step(w,army,at);return;}
    QlcgDollLifeCamp *camp=army_roster(w,army);
    if (!camp || !army->members) {qlcg_army_finish(w,army,army->faction);return;}
    feed_party(army,camp,qlcg_doll_game_day(at));
    const TerritoryFaction *f=faction_at(w,army->faction);
    if (army->phase==ARMY_CAMPED) {
        qlcg_army_remove_camp(w,army->id);army->phase=army->returning?ARMY_RETURNING:ARMY_MARCHING;
    }
    if (!army->returning && (!still_target(w,army) || !knows_authority(w,army,false))) qlcg_army_return(w,army,at);
    int x=army->returning?f->cx:army->target_x,z=army->returning?f->cz:army->target_z;
    if (army->cx==x && army->cz==z) {
        if (army->returning) {qlcg_army_finish(w,army,army->faction);return;}
        if (army->phase==ARMY_MARCHING) {
            const TerritoryFaction *other=target_owner(w,x,z);
            army->original_ruler=army->center && other?other->leader_id:0;
            army->phase=ARMY_CONTESTING;army->next_minute=at+CONTEST_MINUTES;
            return;
        }
        army->next_minute=at+CONTEST_MINUTES;
        if (!w->doll_tiered) {
            for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (army->members&camp->active_slots&(1u<<i))
                qlcg_doll_battle_advance(w,qlcg_doll_ref(w,army->faction,camp->residents[i].id),at);
        }
        if (!contest(w,army,camp,at)) {army->phase=ARMY_CONTESTING;return;}
        army->phase=ARMY_VICTORIOUS;
        QlcgDollLifeResident *leader=qlcg_doll_member(w,army->faction,army->leader);
        if (leader && leader->controlled && knows_authority(w,army,true)) return;
        uint8_t axes[DOLL_TEMPORAL_COUNT];
        bool found=leader && qlcg_doll_temporal_unpack(qlcg_doll_resident_personality(leader).temporal,axes) &&
            axes[7]>=6 && knows_authority(w,army,true) && qlcg_army_can_found(w,army);
        qlcg_army_resolve_victory(w,army,found,at);
        return;
    }
    if (army->steps>=3 && qlcg_army_restore_camp(w,army)) {
        army->phase=ARMY_CAMPED;army->next_minute=at+CAMP_MINUTES;
        army->steps=0;return;
    }
    if (plan_step(w,army,x,z,at)) {army->retries=0;return;}
    if (++army->retries>=3) {
        if (!army->returning) qlcg_army_return(w,army,at);
        else army->retries=2;
    }
    army->next_minute=at+CAMP_MINUTES;
}

static void reap(MacroWorld *w) {
    QlcgArmy **link=&w->armies;
    while (*link) {
        QlcgArmy *army=*link;
        if (army->phase==ARMY_DONE) {*link=army->next;free(army);}
        else link=&army->next;
    }
}

void qlcg_armies_move_clock(MacroWorld *w,int64_t minute) {
    if (!w->life_clock_ready || minute==w->life_minute) return;
    int64_t delta=minute-w->life_minute;
    int64_t day_delta=(int64_t)qlcg_doll_game_day(minute)-qlcg_doll_game_day(w->life_minute);
    for (QlcgArmy *army=w->armies;army;army=army->next) {
        army->next_minute+=delta;
        if (army->moving) army->leg_start+=delta;
        int64_t fed=(int64_t)army->fed_day+day_delta;
        army->fed_day=fed<INT32_MIN?INT32_MIN:fed>INT32_MAX?INT32_MAX:(int32_t)fed;
    }
}

void qlcg_armies_clock(MacroWorld *w,double unix_ms,bool flush) {
    const double tick=floor(unix_ms/60000.);
    if (!isfinite(tick) || tick<INT32_MIN*1440. || tick>INT32_MAX*1440.) return;
    int64_t now=(int64_t)tick;
    if (w->life_clock_ready && now<w->life_minute) qlcg_armies_move_clock(w,now);
    bool advanced=false;
    while (true) {
        int64_t due=INT64_MAX;
        for (const QlcgArmy *a=w->armies;a;a=a->next)
            if (a->phase!=ARMY_DONE && a->next_minute<due) due=a->next_minute;
        if (due>now) break;
        if (w->life_clock_ready && due<w->life_minute) due=w->life_minute;
        if (due>now) break;
        qlcg_doll_life_step(w,due*60000.,true);
        advanced=true;
        for (QlcgArmy *a=w->armies;a;a=a->next) {
            if (a->phase==ARMY_DONE || a->next_minute>due) continue;
            advance(w,a,due);
        }
        reap(w);
    }
    qlcg_doll_life_step(w,unix_ms,flush || advanced);
    reap(w);
    for (QlcgArmy *army=w->armies;army;army=army->next) position(w,army,now);
}

static bool has_mission(const MacroWorld *w,int faction,int x,int z) {
    for (const QlcgArmy *army=w->armies;army;army=army->next)
        if (army->phase!=ARMY_DONE && army->faction==faction && !army->returning &&
            army->target_x==x && army->target_z==z) return true;
    return false;
}

void qlcg_armies_day(MacroWorld *w,int day) {
    qlcg_armies_revalidate(w);
    if (!w->opt.natural_evolution) return;
    int tent=qlcg_lot_style_find("tent_1001");
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=faction_at(w,i);
        if (!qlcg_faction_has_territory(f) || qlcg_governance_player(w,f) ||
            ((uint32_t)day+qlcg_hash_str(f->uid))%7 || !qlcg_governance_trait(w,f,GOV_MILITANCY)) continue;
        QlcgGovDiplomacyView known[8];
        size_t count=qlcg_governance_diplomacy(w,f,known,sizeof(known)/sizeof(*known));
        for (size_t j=0;j<count;j++) {
            if (known[j].status!=POLITY_AT_WAR || known[j].partner.plane_x!=w->opt.plane_x ||
                known[j].partner.plane_z!=w->opt.plane_z) continue;
            const TerritoryFaction *other=qlcg_polity_find_faction(w,known[j].partner.camp_uid);
            if (!other || has_mission(w,i,other->cx,other->cz) || !qlcg_gov_can_attack(w,f)) continue;
            bool charter=w->opt.flag_independence && qlcg_governance_trait(w,f,GOV_EXPANSION)>=7;
            if (qlcg_army_send(w,i,other->cx,other->cz,true,tent,0,charter)==ARMY_SENT) break;
        }
    }
}

void qlcg_armies_free(MacroWorld *w) {
    while (w && w->armies) {
        QlcgArmy *army=w->armies;
        w->armies=army->next;
        qlcg_army_remove_camp(w,army->id);
        free(army);
    }
    if (w) w->army_serial=0;
}
