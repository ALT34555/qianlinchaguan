#include "systems/world/settlement/world_lot.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/civilization/world_civ_warehouse.h"
#include "doll_life_internal.h"
#include "systems/civilization/world_governance.h"
#include "doll_ops_hooks.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/surface/surface_stream.h"
#include "doll_family.h"
#include "doll_life_save.h"

#include "doll_cave.h"

#include "doll_social.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_chronicle.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/road/world_road.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/model/buildings/building_model.h"
#include "systems/calendar/calendar.h"
#include "core/math_util.h"
#include "core/binary.h"
#include "core/i18n.h"
#include "platform/platform.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>


static QlcgDollOpsHooks g_doll_ops_hooks;

void qlcg_doll_set_ops_hooks(const QlcgDollOpsHooks *hooks) {
    if (!hooks) return;
    #define QLCG_SET_OP(field) if (hooks->field) g_doll_ops_hooks.field = hooks->field
    QLCG_SET_OP(armies_remove_members);
    QLCG_SET_OP(buckets_expand);
    QLCG_SET_OP(buckets_jobs);
    QLCG_SET_OP(buckets_day);
    QLCG_SET_OP(bucket_add);
    QLCG_SET_OP(bucket_starve);
    QLCG_SET_OP(caravan_remove);
    QLCG_SET_OP(armies_free);
    QLCG_SET_OP(caravan_free_sites);
    QLCG_SET_OP(army_member_type);
    QLCG_SET_OP(caravan_role);
    QLCG_SET_OP(caravan_recall);
    QLCG_SET_OP(army_end_exile);
    QLCG_SET_OP(armies_clock);
    QLCG_SET_OP(caravan_restore_site);
    QLCG_SET_OP(army_travelling_independent);
    #undef QLCG_SET_OP
}

const QlcgDollOpsHooks *qlcg_doll_ops_hooks(void) {
    return &g_doll_ops_hooks;
}

bool qlcg_life_clock_minute(double unix_ms,int64_t *minute) {
    double t=floor(unix_ms/60000.0);
    if (!isfinite(t) || t<((double)INT_MIN+1)*LIFE_DAY_MINUTES ||
        t>((double)INT_MAX-2440588)*LIFE_DAY_MINUTES) return false;
    *minute=(int64_t)t;
    return true;
}

int64_t qlcg_doll_contact_age(const QlcgDollLifeResident *resident,int32_t today) {
    if (!resident || !resident->contact_order) return INT64_MAX;
    int64_t age=(int64_t)today-resident->last_contact_day;
    return age>0?age:0;
}

bool qlcg_doll_record_contact(const MacroWorld *root,QlcgDollRef ref,double unix_ms,QlcgDollContact contact) {
    int64_t minute;
    if (!root || (unsigned)contact>DOLL_CONTACT_FOLLOW || !qlcg_life_clock_minute(unix_ms,&minute)) return false;
    MacroWorld *home;
    QlcgDollLifeResident *r=qlcg_doll_resolve(root,ref,&home,NULL);
    if (!r || r->durability<=0) return false;
    uint64_t order=home->doll_contact_order;
    for (size_t i=0;root->planes && i<root->planes->count;i++) {
        const MacroWorld *plane=root->planes->items[i];
        if (plane->doll_contact_order>order) order=plane->doll_contact_order;
    }
    if (order==UINT64_MAX) return false;
    r->last_contact_day=qlcg_doll_game_day(minute);
    r->contact_order=home->doll_contact_order=order+1;
    if (contact==DOLL_CONTACT_COMBAT) r->player_combat=true;
    return true;
}

bool qlcg_doll_set_following(const MacroWorld *root,QlcgDollRef ref,bool following,double unix_ms) {
    QlcgDollLifeResident *r=qlcg_doll_resolve(root,ref,NULL,NULL);
    if (!r || r->controlled || (following && (!root->active_host.id ||
        !qlcg_doll_record_contact(root,ref,unix_ms,DOLL_CONTACT_FOLLOW)))) return false;
    r->following_player=following;
    return true;
}

int qlcg_life_minute_of_day(int64_t minute) {
    int t=(int)(minute%LIFE_DAY_MINUTES);
    return t<0?t+LIFE_DAY_MINUTES:t;
}
LifeTime qlcg_life_time(const MacroWorld *w,const TerritoryFaction *f,int64_t minute) {
    int offset=qlcg_world_flat(w)||w->circumference<=0?0:qlcg_timezone_offset_min(f->wx,w->circumference);
    int64_t local=minute+offset;
    int clock=qlcg_life_minute_of_day(local);
    return (LifeTime){minute,(int)((minute-qlcg_life_minute_of_day(minute))/LIFE_DAY_MINUTES),
        (int)((local-clock)/LIFE_DAY_MINUTES),clock,offset};
}
struct QlcgDollLife *qlcg_life_state(MacroWorld *w) {
    if (!w->doll_life) w->doll_life=calloc(1,sizeof(*w->doll_life));
    return w->doll_life;
}
QlcgDollLifeCamp *qlcg_life_camp_mutable(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !w->doll_life || !f || !f->active || f->id<0 || f->id>=MAX_FACTIONS) return NULL;
    QlcgDollLifeCamp *camp=w->doll_life->camp[f->id];
    return camp && !memcmp(camp->faction_uid,f->uid,sizeof(f->uid))?camp:NULL;
}

const QlcgDollLifeCamp *qlcg_doll_life_camp(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_life_camp_mutable(w,f);
}
int qlcg_doll_life_reclaim_count(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    int count=0;
    for (uint32_t bits=camp?camp->reclaim_slots:0;bits;bits&=bits-1) count++;
    return count;
}
const QlcgDollLifeCamp *qlcg_doll_life_camp_at(const MacroWorld *w,int faction_id) {
    if (!w || faction_id<0 || faction_id>=w->faction_count || faction_id>=MAX_FACTIONS) return NULL;
    return qlcg_life_camp_mutable(w,w->factions+faction_id);
}

QlcgDollLifeResident qlcg_life_make_camp_body(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot) {
    uint32_t id;
    do {
        uint32_t serial=++w->factions[f->id].generations;
        id=qlcg_doll_resident_id(f,QLCG_LIFE_RESIDENTS+(int)(serial&0x3fffffff));
    } while (!id || qlcg_life_resident_at(camp,id));
    QlcgDollLifeResident r={.id=id,.slot=(uint8_t)slot,.meal_day=INT_MIN,.tea_day=INT_MIN,
        .will=1000,.satiety=600,.energy=800,.social=550,.temperature=37,.seat_slot=-1,.home_slot=-1,
        .last_contact_day=INT32_MIN,.last_sim_minute=w->life_minute,.sim_ready=w->life_clock_ready};
    r.durability=r.max_days=qlcg_doll_lifespan(id);
    qlcg_doll_init_adult(&r);
    return r;
}
void qlcg_doll_repair_links(QlcgDollLifeCamp *camp) {
    QlcgDollLifeResident *chair=qlcg_life_resident_at(camp,camp->chair_owner);
    if (!chair || chair->task!=DOLL_LIFE_TEA || !qlcg_life_resident_at(camp,chair->partner_id)) camp->chair_owner=0;
    if (!qlcg_life_resident_at(camp,camp->guard_owner)) camp->guard_owner=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=&camp->residents[i];
        if (!qlcg_life_resident_at(camp,r->partner_id)) {
            int mate=i^1;
            r->partner_id=(camp->active_slots&(1u<<mate))?camp->residents[mate].id:0;
            r->closeness=0;
            if (r->task==DOLL_LIFE_TEA) qlcg_life_routine(r);
        }
        if (r->target==DOLL_LIFE_CHAIR && camp->chair_owner!=r->id) qlcg_life_routine(r);
    }
}
void qlcg_life_reclaim_pending(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    if (!camp->reclaim_slots) return;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        uint32_t bit=1u<<i;
        if ((camp->reclaim_slots&bit) && qlcg_civ_warehouse_reclaim_inventory(w,f,&camp->residents[i].inventory)) {
            inventory_reset(&camp->residents[i].inventory);
            camp->reclaim_slots&=~bit;
        }
    }
}

void qlcg_life_retire_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot) {
    QlcgDollLifeResident *r=camp->residents+slot;
    qlcg_doll_unplace(w,f,r);
    if (qlcg_civ_warehouse_reclaim_inventory(w,f,&r->inventory)) {
        *r=(QlcgDollLifeResident){0};
    } else {
        Inventory pending=r->inventory;
        *r=(QlcgDollLifeResident){.inventory=pending};
        camp->reclaim_slots|=1u<<slot;
    }
}

void qlcg_life_discard_tier_layout(QlcgDollLifeCamp *camp) {
    free(camp->tier_layout);
    camp->tier_layout=NULL;
}

void qlcg_doll_life_drop_camp(MacroWorld *w,int faction) {
    if (!w || !w->doll_life || faction<0 || faction>=MAX_FACTIONS) return;
    QlcgDollLifeCamp *camp=w->doll_life->camp[faction];
    if (!camp) return;
    qlcg_camp_nav_free(camp->nav);
    qlcg_life_discard_tier_layout(camp);
    free(camp);
    w->doll_life->camp[faction]=NULL;
}

void qlcg_doll_retire_slot(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot) {
    if (!w || !f || !camp || slot<0 || slot>=QLCG_LIFE_RESIDENTS) return;
    if (!(camp->active_slots&(1u<<slot))) return;
    TerritoryFaction *fm=w->factions+f->id;
    int job=qlcg_doll_job(camp->residents[slot].role);
    QlcgDollFamilyRef parent=qlcg_doll_family_ref(w,camp->residents+slot);
    if (camp->residents[slot].durability<=0)
        qlcg_doll_chronicle_death(w,f,camp->residents+slot,w->life_minute);
    if (job>=0 && fm->occupations[job]) fm->occupations[job]--;
    if (g_doll_ops_hooks.armies_remove_members) g_doll_ops_hooks.armies_remove_members(w,f->id,1u<<slot);
    qlcg_life_retire_resident(w,f,camp,slot);
    camp->active_slots&=~(1u<<slot);
    camp->revision++;
    qlcg_doll_repair_links(camp);
    qlcg_civ_population_changed(w,fm);
    if (!camp->active_slots && camp->bucket_count && g_doll_ops_hooks.buckets_expand)
        g_doll_ops_hooks.buckets_expand(w,fm,camp,w->life_minute);
    if (!camp->active_slots) {
        fm->leader_id=0;fm->leader_name[0]=0;
        w->territory_revision++;
    } else if (fm->leader_id && !qlcg_life_resident_at(camp,fm->leader_id)) {
        QlcgDollLifeResident *heir=qlcg_life_choose_heir(w,camp,parent,0,NULL);
        if (heir) {qlcg_life_elect_leader(w,fm,heir);w->territory_revision++;}
    }
}

static void sync_population(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];memcpy(remaining,f->occupations,sizeof(remaining));
    if (g_doll_ops_hooks.buckets_jobs) g_doll_ops_hooks.buckets_jobs(camp,remaining);
    unsigned mask=0;
    for (int pass=0;pass<3;pass++) for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *r=&camp->residents[i];
        int job=qlcg_doll_job(r->role);
        if (!(camp->active_slots&(1u<<i)) || !r->id || job<0) continue;
        bool keep=(qlcg_doll_away(camp)&(1u<<i)) || qlcg_doll_named(r) || r->combat.struck || r->gestation_minutes ||
                  r->controlled || r->id==f->leader_id || r->placed || r->following_player || r->battle_opponent.id ||
                  qlcg_doll_contact_age(r,qlcg_doll_game_day(w->life_minute))<=7 ||
                  qlcg_doll_reputation_active(r,qlcg_doll_game_day(w->life_minute));
        bool essential=r->controlled || r->id==f->leader_id || qlcg_doll_levels(r).influence>=DOLL_REPUTATION_PUBLIC;
        if ((essential?0:keep?1:2)!=pass || remaining[job]<=0) continue;
        mask|=1u<<i;remaining[job]--;
    }
    if (g_doll_ops_hooks.caravan_remove) g_doll_ops_hooks.caravan_remove(w,camp,(camp->active_slots&~mask),true);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&~mask)&(1u<<i))
        qlcg_life_retire_resident(w,f,camp,i);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if ((mask|camp->reclaim_slots)&(1u<<i)) continue;
        QlcgDollLifeResident *r=&camp->residents[i];
        int job=qlcg_doll_next_job(remaining,i);
        if (job<0) continue;
        if (!r->id) *r=qlcg_life_make_camp_body(w,f,camp,i);
        r->role=(uint8_t)qlcg_doll_job_role(job);
        remaining[job]--; mask|=1u<<i;
    }
    if (mask!=camp->active_slots) {
        camp->active_slots=mask;
        qlcg_doll_repair_links(camp);
    }
    if (!f->leader_id && mask && qlcg_life_camp_mutable(w,f)==camp) {
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (mask&(1u<<i)) {
            qlcg_life_elect_leader(w,w->factions+f->id,camp->residents+i);
            w->territory_revision++;
            break;
        }
    }
}
void qlcg_doll_life_sync_population(MacroWorld *w,int faction) {
    TerritoryFaction *f=&w->factions[faction];
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    if (camp) sync_population(w,f,camp);
}
QlcgDollLifeResident *qlcg_life_resident_at(QlcgDollLifeCamp *camp,uint32_t id) {
    if (id) for (uint32_t slots=camp->active_slots;slots;slots&=slots-1) { unsigned i=qlcg_ctz32(slots); if (camp->residents[i].id==id) return camp->residents+i; }
    return NULL;
}
const QlcgDollLifeResident *qlcg_doll_life_find(const MacroWorld *w,const TerritoryFaction *f,uint32_t id) {
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    return camp?qlcg_life_resident_at(camp,id):NULL;
}

static QlcgDollLifeResident *resident_by_faction(const MacroWorld *w,int faction_id,uint32_t id) {
    if (w && faction_id==-1) {
        for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent) if (r->id==id) return r;
        return NULL;
    }
    if (!w || faction_id<0 || faction_id>=w->faction_count || faction_id>=MAX_FACTIONS) return NULL;
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,w->factions+faction_id);
    return camp?qlcg_life_resident_at(camp,id):NULL;
}

const Inventory *qlcg_doll_life_inventory(const MacroWorld *w,int faction_id,uint32_t id) {
    const QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    return r?&r->inventory:NULL;
}

bool qlcg_doll_life_swap_inventory(MacroWorld *w,int faction_id,uint32_t id,Inventory *inventory) {
    QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    if (!r || !inventory || !inventory_validate(inventory) || !inventory_validate(&r->inventory)) return false;
    Inventory next=r->inventory;
    uint32_t capacity=next.capacity_g;
    next.capacity_g=inventory->capacity_g;
    r->inventory=*inventory;
    r->inventory.capacity_g=capacity;
    *inventory=next;
    return true;
}

bool qlcg_doll_life_give(MacroWorld *w,int faction_id,uint32_t id,Inventory *inventory,InventoryPosition position) {
    QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    return r && !r->controlled && inventory_transfer_one(inventory,position,&r->inventory);
}

bool qlcg_doll_life_set_controlled(MacroWorld *w,int faction_id,uint32_t id,bool controlled) {
    QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    if (!r) return false;
    if (controlled) {
        r->cave_mode=DOLL_CAVE_NONE;r->cave_entered=false;r->cave_feet=false;
    } else {
        r->wild_unseen_minutes=0;r->wild_mode=DOLL_WILD_NONE;r->door_blend=0;
        r->wild_goal_x=r->wild_goal_z=0;r->forage_progress=0;
    }
    r->walk_arrived=false;
    r->controlled=controlled;
    return true;
}

bool qlcg_doll_life_set_pose(MacroWorld *w,int faction_id,uint32_t id,float x,float z,float yaw) {
    QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    if (!r || !isfinite(x) || !isfinite(z) || !isfinite(yaw)) return false;
    r->x=x;r->z=z;r->yaw=yaw;
    r->moving=false;r->indoor=false;
    return true;
}
bool qlcg_doll_life_attach(MacroWorld *w,const QlcgDollLifeCamp *camp) {
    qlcg_doll_register_world_hooks();
    if (!w || !camp || camp->faction_id<0 || camp->faction_id>=w->faction_count || camp->faction_id>=MAX_FACTIONS) return false;
    const TerritoryFaction *f=w->factions+camp->faction_id;
    if (!f->active || f->id!=camp->faction_id || memcmp(camp->faction_uid,f->uid,sizeof(f->uid))) return false;
    struct QlcgDollLife *state=qlcg_life_state(w);
    if (!state) return false;
    QlcgDollLifeCamp *copy=malloc(sizeof(*copy));
    if (!copy) return false;
    *copy=*camp;
    copy->nav=NULL;
    copy->tier_layout=NULL;
    copy->last_move_ms=NAN;
    sync_population(w,f,copy);
    qlcg_doll_life_drop_camp(w,copy->faction_id);
    state->camp[copy->faction_id]=copy;
    return true;
}
void qlcg_doll_life_free(MacroWorld *w) {
    if (g_doll_ops_hooks.armies_free) g_doll_ops_hooks.armies_free(w);
    if (!w) return;
    if (g_doll_ops_hooks.caravan_free_sites) g_doll_ops_hooks.caravan_free_sites(w);
    qlcg_doll_family_free(w);
    qlcg_doll_reputation_free(w);
    while (w->independent) {
        QlcgDollLifeResident *r=w->independent;
        w->independent=r->next_independent;
        free(r);
    }
    w->placed_count=0;
    free(w->placed_refs);w->placed_refs=NULL;w->placed_used=w->placed_capacity=0;
    if (!w->doll_life) return;
    for (int i=0;i<MAX_FACTIONS;i++) qlcg_doll_life_drop_camp(w,i);
    free(w->doll_life->wild_active.refs);
    for (int i=0;i<4;i++) free(w->doll_life->independent_bands[i].members);
    free(w->doll_life->tier_camps);free(w->doll_life->candidates);
    free(w->doll_life);
    w->doll_life=NULL;
}
QlcgDollLifeStats qlcg_doll_life_stats(const MacroWorld *w) {
    return w && w->doll_life?w->doll_life->stats:(QlcgDollLifeStats){0};
}

void qlcg_life_layout_for(const MacroWorld *w,const TerritoryFaction *f,LifeLayout *layout) {
    *layout=(LifeLayout){.chair_slot=-1,.world=w,.origin={f->wx,f->wz}};
    qlcg_doll_prepare_camp(w,f,&layout->camp);
    layout->policies=qlcg_faction_policy_effective(w,f);
    QlcgDollCamp *camp=&layout->camp;
    float x=QLCG_SETTLEMENT_PLAZA_X+1.5f,z=2.f;
    if (camp->has_lot_fire) {x=QLCG_SETTLEMENT_PLAZA_X+camp->campfire[0];z=camp->campfire[1];}
    layout->hearth_x=x*camp->cosine-z*camp->sine;
    layout->hearth_z=x*camp->sine+z*camp->cosine;
    layout->has_tea=qlcg_lot_facility(w,f,true,&layout->tea);
    layout->no_chair=!layout->has_tea && qlcg_lot_local(w,f->cx,f->cz);
    for (int i=0;i<camp->part_count&&layout->route.obstacle_count<QLCG_WATCH_OBSTACLES;i++) {
        const QlcgSettlementPart *part=camp->parts+i;
        const QlcgBuildingModel *model=qlcg_lot_model(part->model);
        if (!model) continue;
        if (model->kind==QLCG_BUILDING_ROOM) {
            float half=3.85f*part->scale+.35f;
            layout->route.obstacles[layout->route.obstacle_count++]=(QlcgWatchObstacle){part->x,part->z,half,half,.cos_yaw=1.f};
        } else if (model->kind==QLCG_BUILDING_YARD) {
            float center[2],half[2];
            if (qlcg_settlement_yard_footprint(part,center,half))
                layout->route.obstacles[layout->route.obstacle_count++]=(QlcgWatchObstacle){
                    center[0],center[1],half[0]+.35f,half[1]+.35f,.cos_yaw=1.f};
        }
    }
}

void qlcg_life_sync_chair(QlcgDollLifeCamp *camp,const LifeLayout *layout) {
    float c=layout->camp.cosine,s=layout->camp.sine;
    float x=layout->has_tea?layout->tea.x:11.55f*c+2.25f*s;
    float z=layout->has_tea?layout->tea.z:11.55f*s-2.25f*c;
    if (layout->no_chair || fabsf(x-camp->chair_x)>.35f || fabsf(z-camp->chair_z)>.35f) camp->chair_owner=0;
    camp->chair_x=x;camp->chair_z=z;camp->chair_yaw=layout->has_tea?-layout->tea.yaw:-layout->camp.yaw;
    camp->chair_named=layout->has_tea && qlcg_lot_is_seat(layout->tea.model);
    camp->chair_generated=!layout->has_tea && !layout->no_chair;
}

void qlcg_life_sync_nav_usage(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeLayout *layout) {
    QlcgCampNavCache *nav=layout->nav;
    qlcg_camp_nav_clear_usage(nav);
    int field=qlcg_camp_find_field_work(nav,-1,0,0,0);
    if(field>=0) {
        layout->camp.has_field_station=true;
        layout->camp.field_station[0]=nav->slots[field].x;
        layout->camp.field_station[1]=nav->slots[field].z;
    }
    layout->chair_slot=qlcg_camp_seat_at(nav,camp->chair_x,camp->chair_z,.35f);
    const QlcgDollLifeResident *host=qlcg_doll_resolve(w,w->active_host,NULL,NULL);
    if (host && host->controlled && host->placed && host->plane_x==w->opt.plane_x && host->plane_z==w->opt.plane_z) {
        float x=qlcg_camp_wrap_dx(w,host->wx-f->wx),z=host->wz-f->wz;
        qlcg_camp_nav_mark_used(nav,qlcg_camp_seat_at(nav,x,z,.45f),host->id);
        qlcg_camp_nav_mark_used(nav,qlcg_camp_workbench_at(nav,x,z,.48f),host->id);
    }
    if (camp->chair_owner && layout->chair_slot>=0 &&
        !qlcg_camp_nav_mark_used(nav,layout->chair_slot,camp->chair_owner)) camp->chair_owner=0;
    int altar=(layout->policies&QLCG_FACTION_POLICY_PRAYER) && layout->camp.has_altar?qlcg_life_prayer_altar_slot(layout):-1;
    for (uint32_t slots=camp->active_slots;slots;slots&=slots-1) {
        QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
        if (r->task==DOLL_LIFE_TEA && r->seat_slot>=0 &&
            !qlcg_camp_nav_mark_used(nav,r->seat_slot,r->id)) r->seat_slot=-1;
        if(r->work_lease && (r->placed || r->controlled || r->combat.unconscious ||
           (r->task!=DOLL_LIFE_ROUTINE && r->task!=DOLL_LIFE_HARVEST) ||
           !qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id))) {
            r->work_lease=0;r->work_approach=0;r->work.active=false;
        }
        if (r->placed) continue;
        if (altar>=0 && r->prayer.place && !r->controlled && (!layout->tiered || r->sim_tier<=DOLL_TIER_T5))
            qlcg_camp_nav_mark_used(nav,altar,r->id);
        if (qlcg_doll_named(r) && r->home_slot<0 && nav->home_count && (r->home<QLCG_SETTLEMENT_PARTS || r->home_bound))
            qlcg_camp_resolve_home(nav,camp,r);
        if (r->indoor) qlcg_camp_nav_mark_used(nav,r->home_slot,r->id);
    }
}
static void setup_resident(const MacroWorld *w,QlcgDollLifeResident *r,const QlcgDollCamp *layout,LifeTime time,int slot,int rooms) {
    const TerritoryFaction *f=layout->faction;
    *r=(QlcgDollLifeResident){.id=qlcg_doll_resident_id(f,slot),.partner_id=qlcg_doll_resident_id(f,slot^1),
        .slot=(uint8_t)slot,.role=(uint8_t)(slot%QLCG_DOLL_RESIDENTS),.home=(uint8_t)(rooms?slot%rooms:QLCG_SETTLEMENT_PARTS),
        .seat_slot=-1,.home_slot=-1,.meal_day=INT_MIN,.tea_day=INT_MIN,.will=QLCG_LIFE_NEED_MAX,.temperature=37,.satiety=(uint16_t)(580+(slot%12)*21),
        .energy=(uint16_t)(slot==DOLL_ROLE_PATROL?160:900-slot*8),.social=(uint16_t)(280+(slot%12)*22),
        .last_contact_day=INT32_MIN,.last_sim_minute=w->life_minute,.sim_ready=w->life_clock_ready};
    r->durability=r->max_days=qlcg_doll_lifespan(r->id);
    qlcg_doll_init_adult(r);
    QlcgDollSample sample;
    if (qlcg_doll_sample_resident(layout,slot,r->role,r->id,time.minute*60000.0,time.offset,&sample)) {
        r->x=sample.x;r->z=sample.z;r->yaw=sample.yaw;r->routine_state=(uint8_t)sample.state;r->routine_motion=sample.motion;r->indoor=sample.indoor&&rooms>0;
        if (sample.indoor && rooms) {
            r->x=layout->parts[r->home].x;r->z=layout->parts[r->home].z;
        }
    }
}

static void seed_residents(const MacroWorld *w,const QlcgDollCamp *layout,LifeTime time,QlcgDollLifeCamp *camp) {
    int rooms=0;
    while (rooms<layout->part_count) {
        const QlcgBuildingModel *model=qlcg_lot_model(layout->parts[rooms].model);
        if (!model || model->kind!=QLCG_BUILDING_ROOM) break;
        rooms++;
    }
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) setup_resident(w,camp->residents+i,layout,time,i,rooms);
    const TerritoryFaction *f=layout->faction;
    QlcgDollLifeResident *leader=camp->residents;
    if (leader->id!=f->leader_id) return;
    snprintf(leader->name,sizeof(leader->name),"%s",f->leader_name);
    const QlcgLot *center=qlcg_lot_local(w,f->cx,f->cz);
    if (center && center->type==LOT_FLAG && center->flag_phase==QLCG_FLAG_READY) {
        leader->home_bound=true;
        leader->home_cx=f->cx;
        leader->home_cz=f->cz;
        leader->home_part=0;
    }
}

void qlcg_doll_life_seed_residents(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    QlcgDollCamp layout;
    qlcg_doll_prepare_camp(w,f,&layout);
    seed_residents(w,&layout,qlcg_life_time(w,f,camp->last_minute),camp);
}

static QlcgDollLifeCamp *ensure_camp(MacroWorld *w,const TerritoryFaction *f,LifeTime time,const LifeLayout *layout) {
    QlcgDollLifeCamp *existing=qlcg_life_camp_mutable(w,f);
    if (existing) return existing;
    QlcgDollLifeCamp *camp=calloc(1,sizeof(*camp));
    if (!camp) return NULL;
    memcpy(camp->faction_uid,f->uid,sizeof(f->uid));
    camp->faction_id=f->id;camp->guard_day=INT_MIN;camp->tier=DOLL_LIFE_DORMANT;
    camp->last_minute=time.minute-1;
    camp->last_move_ms=NAN;
    qlcg_life_sync_chair(camp,layout);
    for (int p=0;p<QLCG_CIV_FARMS;p++) camp->crops[p].day=INT_MIN;
    seed_residents(w,&layout->camp,time,camp);
    sync_population(w,f,camp);
    QlcgDollLifeResident *leader=qlcg_life_resident_at(camp,f->leader_id);
    if (leader) {
        const char *clan=qlcg_culture_pick_name(w,f,leader->id,true);
        if (clan) qlcg_doll_found_clan(w,&leader->clan,clan);
    }
    qlcg_doll_life_drop_camp(w,f->id);
    w->doll_life->camp[f->id]=camp;
    int64_t elapsed=(int64_t)llround(fmax(0,w->life_days-f->doll_birth_day)*LIFE_DAY_MINUTES);
    if (elapsed && camp->active_slots) {
        qlcg_life_age_camp(w,w->factions+f->id,camp,time.minute-elapsed,elapsed,f->doll_birth_day);
    }
    return w->doll_life->camp[f->id];
}

QlcgDollLifeResident *qlcg_life_move_town_resident(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                                 int index,int slot,double unix_ms) {
    QlcgTownResident incoming=f->residents[index];
    QlcgDollLifeResident *r=camp->residents+slot;
    LifeTime time=qlcg_life_time(w,f,(int64_t)floor(unix_ms/60000.));
    QlcgDollSample pose;
    if (!qlcg_doll_sample_town(w,f,index,unix_ms,time.offset,&pose)) return NULL;
    if (camp->active_slots&(1u<<slot)) {
        int job=qlcg_doll_job(r->role);
        if (job<0 || !f->occupations[job]) return NULL;
        QlcgTownResident outgoing=incoming;
        outgoing.id=r->id;outgoing.job=(uint8_t)job;
        int dx=r->home_cx-f->town_cx,dz=r->home_cz-f->town_cz;
        if (r->home_bound && dx>=INT8_MIN && dx<=INT8_MAX && dz>=INT8_MIN && dz<=INT8_MAX) {
            outgoing.dx=(int8_t)dx;outgoing.dz=(int8_t)dz;
        }
        f->residents[index]=outgoing;f->occupations[job]--;
    } else f->residents[index]=f->residents[--f->additional_residents];
    QlcgDollCamp layout={.faction=f,.cosine=1};
    setup_resident(w,r,&layout,time,slot,0);
    r->id=incoming.id;r->role=(uint8_t)qlcg_doll_job_role(incoming.job);
    r->durability=r->max_days=qlcg_doll_lifespan(r->id);qlcg_doll_init_adult(r);
    r->home_cx=f->town_cx+incoming.dx;r->home_cz=f->town_cz+incoming.dz;
    r->x=(r->home_cx-f->cx)*CHUNK_SIZE+pose.x;r->z=(r->home_cz-f->cz)*CHUNK_SIZE+pose.z;
    r->yaw=pose.yaw;r->indoor=pose.indoor;r->routine_state=(uint8_t)pose.state;r->routine_motion=pose.motion;
    const QlcgLot *lot=qlcg_lot_local(w,r->home_cx,r->home_cz);
    if (lot && lot->type==LOT_CUSTOM) {
        int door=qlcg_lot_primary_entrance(lot);
        if (qlcg_lot_entrance_ready(lot,door)) {
            int cx=r->home_cx-lot->offset_x,cz=r->home_cz-lot->offset_z;
            if (qlcg_claims_canonical(w,&cx,cz)) {
                r->home_cx=cx;r->home_cz=cz;
                r->home_part=QLCG_CUSTOM_HOME_PART;r->home_bound=true;
            }
        }
    } else if (lot) for (int j=0;j<lot->count;j++) {
        const QlcgBuildingModel *m=qlcg_lot_model(lot->parts[j].model);
        if (m && m->kind==QLCG_BUILDING_ROOM) {r->home_part=(uint16_t)j;r->home_bound=true;break;}
    }
    f->occupations[incoming.job]++;camp->active_slots|=1u<<slot;camp->revision++;
    qlcg_doll_repair_links(camp);qlcg_civ_population_changed(w,f);
    return r;
}
const QlcgDollLifeResident *qlcg_doll_life_ensure_resident(MacroWorld *w,const TerritoryFaction *f,
                                                         uint32_t id,double unix_ms) {
    if (!w || !f || !f->active || (unsigned)f->id>=(unsigned)w->faction_count || w->factions+f->id!=f ||
        !id || !isfinite(unix_ms)) return NULL;
    int index=0;
    while (index<f->additional_residents && f->residents[index].id!=id) index++;
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    if (!camp) {
        if (index==f->additional_residents) {
            int slot=0,core=qlcg_civ_npc_count(w,f)-f->additional_residents;
            while (slot<core && qlcg_doll_resident_id(f,slot)!=id) slot++;
            if (slot==core) return NULL;
        }
        camp=qlcg_doll_roster(w,f->id,unix_ms);
        if (!camp) return NULL;
    }
    QlcgDollLifeResident *known=qlcg_life_resident_at(camp,id);
    if (known || index>=f->additional_residents || f->residents[index].id!=id) return known;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (!((camp->active_slots|camp->reclaim_slots)&(1u<<i)))
        return qlcg_life_move_town_resident(w,w->factions+f->id,camp,index,i,unix_ms);
    for (int i=QLCG_LIFE_RESIDENTS-1;i>=0;i--) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!(qlcg_doll_away(camp)&(1u<<i)) && !r->family_id && !r->gestation_minutes && qlcg_doll_adult(r) &&
            r->id!=camp->guard_owner && r->id!=camp->chair_owner && !inventory_has_items(&r->inventory) &&
            !qlcg_doll_life_resident_retained(w,f,r))
            return qlcg_life_move_town_resident(w,w->factions+f->id,camp,index,i,unix_ms);
    }
    return NULL;
}

QlcgDollLifeCamp *qlcg_doll_roster(MacroWorld *w,int faction,double unix_ms) {
    qlcg_doll_register_world_hooks();
    if (!w || faction<0 || faction>=w->faction_count || !w->factions[faction].active) return NULL;
    TerritoryFaction *f=&w->factions[faction];
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    if (camp) return camp;
    if (!f->leader_id && !qlcg_civ_npc_count(w,f)) {
        for (int role=0;role<3;role++) f->occupations[role]=1;
        f->leader_id=qlcg_doll_resident_id(f,0);
        if (!f->leader_name[0]) {
            if (f->auto_name[0]) qlcg_faction_name_leader(f);
            else qlcg_faction_generate_name(f,f->origin_type_id,&w->opt);
        }
    }
    int64_t minute;
    if (!qlcg_life_clock_minute(unix_ms,&minute) || !qlcg_life_state(w)) return NULL;
    LifeLayout layout;
    qlcg_life_layout_for(w,f,&layout);
    return ensure_camp(w,f,qlcg_life_time(w,f,minute),&layout);
}

QlcgDollLifeResident *qlcg_doll_member(MacroWorld *w,int faction,uint32_t id) {
    return resident_by_faction(w,faction,id);
}

void qlcg_life_add_independent(MacroWorld *w,QlcgDollLifeResident **list,QlcgDollLifeResident *r) {
    if (list==&w->independent && w->doll_life) w->doll_life->independent_bands_ready=false;
    while (*list && (*list)->id<r->id) list=&(*list)->next_independent;
    r->next_independent=*list;
    *list=r;
}

QlcgDollLifeResident *qlcg_life_make_independent(MacroWorld *w) {
    uint32_t id=0;
    while (!id && w->independent_serial<UINT32_MAX)
        id=qlcg_hash_u32(w->opt.seed^(++w->independent_serial));
    if (!id) return NULL;
    QlcgDollLifeResident *r=calloc(1,sizeof(*r));
    if (!r) return NULL;
    r->id=id;r->durability=r->max_days=qlcg_doll_lifespan(id);
    r->will=1000;r->satiety=700;r->social=700;r->energy=850;r->temperature=37;
    r->meal_day=r->tea_day=INT_MIN;
    qlcg_doll_init_adult(r);
    return r;
}

QlcgDollLifeResident *qlcg_doll_new_body(MacroWorld *w,int faction,const char *name,double unix_ms) {
    QlcgDollLifeResident *r=NULL;
    if (faction<0) {
        r=qlcg_life_make_independent(w);
        if (!r) return NULL;
        qlcg_life_add_independent(w,&w->independent,r);
    } else {
        QlcgDollLifeCamp *camp=qlcg_doll_roster(w,faction,unix_ms);
        if (!camp || (camp->active_slots|camp->reclaim_slots)==UINT32_MAX ||
            qlcg_civ_npc_count(w,&w->factions[faction])>=QLCG_LIFE_RESIDENTS) return NULL;
        uint32_t prev=camp->active_slots;
        w->factions[faction].occupations[DOLL_ROLE_GATHER]++;
        sync_population(w,&w->factions[faction],camp);
        qlcg_civ_population_changed(w,&w->factions[faction]);
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&~prev)&(1u<<i)) {r=camp->residents+i;break;}
    }
    if (r) {
        if (!name || !qlcg_doll_life_set_name(w,faction,r->id,name) || !qlcg_doll_named(r))
            qlcg_doll_life_set_name(w,faction,r->id,tr("doll.resident"));
        r->height=w->opt.height_cm*.01f;
        r->plane_x=w->opt.plane_x;r->plane_z=w->opt.plane_z;
    }
    return r;
}
static void unbind_transferred_home(QlcgDollLifeResident *r) {
    r->home_bound=false;
    r->home_part=0;
    r->home_slot=r->seat_slot=-1;
    r->work_lease=-1;
    r->nav_count=r->nav_index=0;
    r->walk_arrived=false;
    r->moving=false;
}

static void set_transferred_host(MacroWorld *w,QlcgDollRef old,QlcgDollRef updated,
                                 const QlcgDollLifeResident *r) {
    if (qlcg_doll_ref_equal(&w->active_host,&old)) {
        qlcg_world_set_active_host(w,updated);
        if (w->active_host_inventory) *w->active_host_inventory=r->inventory;
    }
    if (qlcg_doll_ref_equal(&w->saved_host,&old)) w->saved_host=updated;
}

QlcgDollLifeResident *qlcg_doll_transfer_resident(MacroWorld *w,int from,int slot,int to,
                                                 QlcgDollLifeResident *reserve,bool outside) {
    QlcgDollLifeCamp *source=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,from);
    QlcgDollLifeCamp *target=to<0?NULL:(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,to);
    if (!source || source==target || (unsigned)slot>=QLCG_LIFE_RESIDENTS || !(source->active_slots&(1u<<slot))) return NULL;
    QlcgDollLifeResident *resident=source->residents+slot;
    QlcgDollRef old=qlcg_doll_ref(w,from,resident->id);
    QlcgDollRef new_ref=qlcg_doll_ref(w,to,resident->id);
    int room=-1;
    if (target && !qlcg_life_resident_at(target,resident->id)) {
        uint32_t used=target->active_slots|target->reclaim_slots;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (!(used&(1u<<i))) {room=i;break;}
    }
    if (room<0) {
        if (!reserve || w->independent_serial==UINT32_MAX || qlcg_doll_member(w,-1,resident->id)) return NULL;
        new_ref=qlcg_doll_ref(w,-1,resident->id);
    }
    QlcgDollLifeResident moved=*resident;
    const Inventory *live=qlcg_doll_social_inventory(w,resident);
    if (live) moved.inventory=*live;
    bool placed=moved.controlled || outside;
    if (!moved.placed) {
        moved.wx=w->factions[from].wx+moved.x;moved.wz=w->factions[from].wz+moved.z;
        moved.plane_x=w->opt.plane_x;moved.plane_z=w->opt.plane_z;
    }
    MacroWorld *place=qlcg_infinite_find(w,moved.plane_x,moved.plane_z);
    if (placed && !qlcg_doll_index(place,new_ref,true)) return NULL;
    qlcg_doll_unplace(w,w->factions+from,resident);
    int job=qlcg_doll_job(moved.role);
    if (job<0) job=DOLL_JOB_FORAGER;
    if (w->factions[from].occupations[job]) w->factions[from].occupations[job]--;
    source->active_slots&=~(1u<<slot);
    *resident=(QlcgDollLifeResident){0};
    unbind_transferred_home(&moved);
    moved.placed=placed;moved.travelled=true;
    if (room<0) {
        moved.slot=0;
        if (to>=0) memcpy(moved.affiliation,w->factions[to].uid,sizeof(moved.affiliation));
        else moved.affiliation[0]=0;
        *reserve=moved;
        w->independent_serial++;
        qlcg_life_add_independent(w,&w->independent,reserve);
        resident=reserve;
    } else {
        const TerritoryFaction *f=w->factions+to;
        moved.affiliation[0]=0;moved.slot=(uint8_t)room;
        moved.x=placed?moved.wx-f->wx:9.f;
        moved.z=placed?moved.wz-f->wz:room*.7f-3.f;
        if (!placed) {moved.wx=f->wx+moved.x;moved.wz=f->wz+moved.z;moved.indoor=false;moved.cave_feet=false;}
        target->active_slots|=1u<<room;
        resident=target->residents+room;*resident=moved;
        if (placed) w->placed_count++;
        w->factions[to].occupations[job]++;
        target->revision++;qlcg_civ_population_changed(w,f);
        qlcg_doll_repair_links(target);
    }
    qlcg_doll_family_move(w,room<0?-1:to,resident);
    set_transferred_host(w,old,new_ref,resident);
    source->revision++;
    qlcg_doll_repair_links(source);
    qlcg_civ_population_changed(w,w->factions+from);
    return resident;
}

bool qlcg_doll_join_expedition_host(MacroWorld *w,QlcgDollLifeResident *resident,int faction) {
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,faction,w->life_minute*60000.);
    if (!camp || !resident) return false;
    QlcgDollLifeResident **link=&w->independent;
    while (*link && *link!=resident) link=&(*link)->next_independent;
    if (!*link) return false;
    TerritoryFaction *f=w->factions+faction;
    memcpy(resident->affiliation,f->uid,sizeof(resident->affiliation));
    uint32_t used=camp->active_slots|camp->reclaim_slots;
    for (int slot=0;slot<QLCG_LIFE_RESIDENTS;slot++) {
        if (used&(1u<<slot)) continue;
        if (qlcg_life_resident_at(camp,resident->id)) return false;
        QlcgDollRef old=qlcg_doll_ref(w,-1,resident->id),ref=qlcg_doll_ref(w,faction,resident->id);
        MacroWorld *place=qlcg_infinite_find(w,resident->plane_x,resident->plane_z);
        if (resident->controlled && !qlcg_doll_index(place,ref,true)) return false;
        qlcg_doll_index(place,old,false);
        *link=resident->next_independent;
        if (w->doll_life) w->doll_life->independent_bands_ready=false;
        QlcgDollLifeResident *moved=camp->residents+slot;
        *moved=*resident;
        free(resident);
        moved->slot=(uint8_t)slot;moved->affiliation[0]=0;moved->next_independent=NULL;
        moved->x=moved->wx-f->wx;moved->z=moved->wz-f->wz;
        moved->placed=moved->controlled;
        if (moved->placed) w->placed_count++;
        int job=qlcg_doll_job(moved->role);
        f->occupations[job>=0?job:DOLL_JOB_FORAGER]++;
        camp->active_slots|=1u<<slot;
        camp->revision++;
        qlcg_doll_family_move(w,faction,moved);
        set_transferred_host(w,old,ref,moved);
        qlcg_civ_population_changed(w,f);
        return true;
    }
    return false;
}

void qlcg_doll_rekey_camp(MacroWorld *w,int faction,QlcgDollLifeCamp *camp,const char *old_uid) {
    TerritoryFaction *f=w->factions+faction;
    qlcg_life_discard_tier_layout(camp);
    memcpy(camp->faction_uid,f->uid,sizeof(f->uid));
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        QlcgDollRef next=qlcg_doll_ref(w,faction,r->id),old=next;
        memcpy(old.camp_uid,old_uid,sizeof(old.camp_uid));
        if (r->placed) {
            MacroWorld *place=qlcg_infinite_find(w,r->plane_x,r->plane_z);
            qlcg_doll_index(place,old,false);
            qlcg_doll_index(place,next,true);
        }
        qlcg_doll_family_move(w,faction,r);
        set_transferred_host(w,old,next,r);
    }
    for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent)
        if (!strcmp(r->affiliation,old_uid)) memcpy(r->affiliation,f->uid,sizeof(r->affiliation));
    camp->revision++;
}

bool qlcg_doll_in_frustum(const QlcgDollViewScope *scope,float wx,float wz) {
    if (!scope || !scope->active || !scope->has_frustum) return true;
    float lx=wx-scope->frustum_ox,lz=wz-scope->frustum_oz;
    for (int i=0;i<6;i++) {
        const float *p=scope->frustum[i];
        if (p[0]*lx+p[2]*lz+p[3]<-4.f) return false;
    }
    return true;
}

void qlcg_life_materialize_camp_residents(QlcgCampNavCache *nav,QlcgDollLifeCamp *camp,LifeTime time,uint32_t mask) {
    if (!nav || !camp) return;
    bool night=time.clock<360 || time.clock>=1260;
    for (uint32_t slots=mask;slots;slots&=slots-1) {
        QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
        if (r->controlled || r->placed) continue;
        r->nav_count=0;r->nav_index=0;
        if (night && r->id!=camp->guard_owner && nav->home_count && qlcg_life_assigned_home(r)) {
            int hs=qlcg_camp_resolve_home(nav,camp,r);
            if (hs>=0) {
                r->x=nav->slots[hs].x;r->z=nav->slots[hs].z;
                r->indoor=true;r->moving=false;r->door_blend=1.f;
                qlcg_camp_nav_mark_used(nav,hs,r->id);
                continue;
            }
        }
        QlcgAffordanceKind want=AFF_HEARTH;
        if (r->task==DOLL_LIFE_HARVEST || r->role==DOLL_ROLE_GATHER) want=AFF_FIELD_WORK;
        else if (r->role==DOLL_ROLE_MASON || r->role==DOLL_ROLE_CARPENTER) want=AFF_WORKSITE;
        else if (r->role==DOLL_ROLE_PRIEST) want=AFF_ALTAR;
        else if (r->id==camp->guard_owner) want=AFF_WATCH_POST;
        int si=qlcg_camp_find_slot(nav,want,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f);
        if (si<0 && want!=AFF_HEARTH)
            si=qlcg_camp_find_slot(nav,AFF_HEARTH,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f);
        if (si>=0) {
            r->x=nav->slots[si].x;r->z=nav->slots[si].z;r->yaw=nav->slots[si].yaw;
            r->indoor=false;r->door_blend=0;
            qlcg_camp_nav_mark_used(nav,si,r->id);
        }
    }
}

void qlcg_life_step_t0_camp(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                         const QlcgDollViewScope *scope,float dt,uint32_t mask) {
    if (!w || !f || !camp || dt<=0) return;
    bool tiered=scope && scope->tiered;
    QlcgCampNavCache *nav=camp->nav?camp->nav:qlcg_camp_nav_sync(w,f,camp);
    bool checked_work_nav=false;
    float cdt=fminf(dt,.1f);
    for (uint32_t slots=mask&camp->active_slots;slots;slots&=slots-1) {
        unsigned i=qlcg_ctz32(slots);
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed || r->combat.unconscious ||
            (tiered?!qlcg_doll_tier_moves_continuously(r):r->pipe_tier!=DOLL_PIPE_T0)) continue;
        if (r->work_lease && !checked_work_nav) {
            checked_work_nav=true;
            if (nav && (nav->territory_revision!=w->territory_revision || nav->surface_revision!=w->surface_revision ||
                nav->construction_revision!=w->construction_revision || nav->farms_revision!=qlcg_civ_farms_revision(w)))
                nav=qlcg_camp_nav_sync(w,f,camp);
        }
        if(r->work_lease && (!qlcg_life_resident_work(nav,r) || !qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id))) {
            qlcg_camp_nav_release_slot(nav,r->work_lease-1,r->id);
            r->work_lease=0;r->work_approach=0;r->work.active=false;
            r->moving=false;r->nav_count=r->nav_index=0;r->routine_state=DOLL_STATE_IDLE;
        }
        if (r->door_blend>0 && !r->indoor) r->door_blend=fmaxf(0.f,r->door_blend-cdt*2.85f);
        if (r->indoor || !r->moving) continue;
        float speed=qlcg_life_resident_move_speed(w,f->wx+r->x,f->wz+r->z,r,2.4f*qlcg_doll_trait_dexterity(r->id));
        float gx,gz,nx,nz;
        bool direct=qlcg_life_nav_steer(nav,NULL,
            !tiered || r->movement_tier==DOLL_TIER_T0 || r->movement_tier==DOLL_TIER_T4,
            6.f,r,r->walk_x,r->walk_z,&gx,&gz,&nx,&nz);
        float dx=nx-r->x,dz=nz-r->z,d=hypotf(dx,dz);
        float vx=d>.001f?(dx/d)*speed:0.f,vz=d>.001f?(dz/d)*speed:0.f; bool repelled=false;
        float cd_x=scope?qlcg_camp_wrap_dx(w,f->wx+r->x-scope->cam_x):0.f;
        float cd_z=scope?(f->wz+r->z-scope->cam_z):0.f;
        if ((!tiered || r->movement_tier<=DOLL_TIER_T1) && qlcg_dist_within(cd_x,cd_z,96.f,true)) {
            for (uint32_t peers=camp->active_slots&~(1u<<i);peers;peers&=peers-1) {
                const QlcgDollLifeResident *o=camp->residents+qlcg_ctz32(peers);
                if (o->indoor || o->placed) continue;
                float ox=r->x-o->x,oz=r->z-o->z;
                if (qlcg_dist_within(ox,oz,.72f,false)) {
                    float od=hypotf(ox,oz);
                    if (od<=.001f) continue;
                    float rep=(.72f-od)/.72f*1.4f;
                    vx+=(ox/od)*rep;vz+=(oz/od)*rep;repelled=true;
                }
            }
        }
        float vmag=repelled?hypotf(vx,vz):(d>.001f?fabsf(speed):0.f),step=fminf(d,vmag*cdt);
        if (d>.001f && (step<d || r->nav_index+1<r->nav_count)) {
            float mx=vmag>.001f?r->x+(vx/vmag)*step:r->x;
            float mz=vmag>.001f?r->z+(vz/vmag)*step:r->z;
            bool ok=true;
            if (scope && scope->region) {
                float rx=(float)(f->wx+mx-scope->region->center_x);
                float rz=(float)(f->wz+mz-scope->region->center_z);
                float th=qlcg_region_height_at(scope->region,rx,rz);
                if (isfinite(th)) {
                    if (qlcg_region_water_at(scope->region,rx,rz)>th+0.45f) ok=false;
                    if (tiered && r->movement_tier==DOLL_TIER_T0 && r->door_blend<=0) {
                        const QlcgDollType *type=qlcg_doll_settlement_type(f,r->role,r->id);
                        float height=qlcg_doll_body_height(qlcg_doll_body(r,type));
                        if (qlcg_settlement_blocked(scope->region,rx,th,rz,height,.16f)) ok=false;
                    }
                }
            }
            if (ok) {r->x=mx;r->z=mz;r->yaw=atan2f(vx,vz);}
            if (direct && r->nav_index+1<r->nav_count && qlcg_dist_within(gx-r->x,gz-r->z,.35f,true)) r->nav_index++;
        } else if (direct && r->nav_index+1<r->nav_count) {
            r->x=gx;r->z=gz;r->nav_index++;
        } else {
            r->x=nx;r->z=nz;
            if (direct) {
                r->moving=false;r->yaw=r->walk_yaw;r->nav_count=0;r->walk_arrived=true;
            }
        }
    }
}


void qlcg_life_update_wild_worlds(MacroWorld *world,const QlcgWildView *view,QlcgWildActive *active) {
    active->count=0;
    size_t count=world->planes?world->planes->count:1;
    for (size_t i=0;i<count;i++) {
        MacroWorld *home=world->planes?world->planes->items[i]:world;
        if ((!home->placed_count && !home->independent) || !home->life_clock_ready) continue;
        struct QlcgDollLife *state=qlcg_life_state(home);
        if (!state) continue;
        int64_t minute=home->life_minute;
        int64_t elapsed=state->wild_ready && minute>state->last_wild_minute?minute-state->last_wild_minute:0;
        state->last_wild_minute=minute;state->wild_ready=true;
        qlcg_wild_update(home,view,minute,elapsed,view->scope?active:NULL);
    }
}

void qlcg_doll_life_update_view(MacroWorld *w,double unix_ms,double real_dt,
                                int player_cx,int player_cz,const QlcgDollViewScope *scope) {
    int64_t minute;
    if (!w || !qlcg_life_clock_minute(unix_ms,&minute)) return;
    {
        qlcg_doll_register_world_hooks();
        QlcgDollViewScope fallback=scope?*scope:(QlcgDollViewScope){
            .cam_x=(player_cx+.5f)*CHUNK_SIZE,.cam_z=(player_cz+.5f)*CHUNK_SIZE,
            .view_radius_m=256,.standby_radius_m=416,.mid_radius_m=928,.active=true};
        fallback.tiered=true;
        qlcg_life_update_tiers(w,unix_ms,real_dt,player_cx,player_cz,&fallback);
        return;
    }
}
void qlcg_doll_life_update(MacroWorld *w,double unix_ms,double real_dt,int player_cx,int player_cz) {
    qlcg_doll_life_update_view(w,unix_ms,real_dt,player_cx,player_cz,NULL);
}

bool qlcg_doll_life_sample(const QlcgDollCamp *layout,const QlcgDollLifeResident *r,double unix_ms,
                           int offset,QlcgDollSample *out) {
    if (!layout || !layout->faction || !r || !out) return false;
    return qlcg_doll_life_sample_for_day(layout->faction,r,qlcg_doll_camp_day_kind(layout,unix_ms,offset),out);
}

bool qlcg_doll_life_sample_for_day(const TerritoryFaction *f,const QlcgDollLifeResident *r,
                                   QlcgDollDayKind day_kind,QlcgDollSample *out) {
    if (!f || !r || !out) return false;
    const QlcgDollType *type=qlcg_doll_settlement_type(f,r->role,r->id);
    if (!type) return false;
    int state=r->routine_state;
    if (r->moving) {
        if(r->task!=DOLL_LIFE_ROUTINE || (state!=DOLL_STATE_RUN && state!=DOLL_STATE_PATROL)) state=DOLL_STATE_WALK;
    }
    else if (r->task==DOLL_LIFE_REST) state=DOLL_STATE_SLEEP;
    else if (r->task==DOLL_LIFE_MEAL || r->task==DOLL_LIFE_TEA) state=DOLL_STATE_CAMPFIRE;
    else if (r->task==DOLL_LIFE_HARVEST) state=DOLL_STATE_WORK;
    else if (r->task==DOLL_LIFE_SHIFT) state=DOLL_STATE_WATCH;
    if (r->combat.unconscious) state=DOLL_STATE_SLEEP;
    QlcgDollBody body=qlcg_doll_body(r,type);
    *out=(QlcgDollSample){.id=r->id,.slot=r->slot,.role=r->role,.state=state,.x=r->x,.z=r->z,.yaw=r->yaw,
        .moving=r->moving && !r->combat.unconscious,.indoor=r->indoor,.type_id=type->id,
        .type_name=qlcg_doll_profession_name(type),.type=type,
         .day_kind=day_kind,.scale=body.scale,.body=body};
    if (!r->moving && !r->indoor && !r->controlled && !r->placed && !r->combat.unconscious) {
        if (state==DOLL_STATE_CRAFT || state==DOLL_STATE_WORK) out->work=r->work;
        if (r->task==DOLL_LIFE_ROUTINE && state==r->routine_state && !r->battle_opponent.id && !r->prayer.place)
            out->motion=r->routine_motion;
    }
    return true;
}

QlcgDollLifeResident *qlcg_doll_resolve(const MacroWorld *root,QlcgDollRef ref,MacroWorld **home,int *faction) {
    if (!root || !ref.id) return NULL;
    MacroWorld *w=qlcg_infinite_find(root,ref.plane_x,ref.plane_z);
    if (!w) return NULL;
    int f=-1;
    if (ref.camp_uid[0]) {
        f=(int)ref.faction_hint-1;
        if (f<0 || f>=w->faction_count || !w->factions[f].active || strcmp(w->factions[f].uid,ref.camp_uid)) {
            for (f=0;f<w->faction_count;f++)
                if (w->factions[f].active && !strcmp(w->factions[f].uid,ref.camp_uid)) break;
            if (f==w->faction_count) return NULL;
        }
    }
    if (home) *home=w;
    if (faction) *faction=f;
    return qlcg_doll_member(w,f,ref.id);
}

QlcgDollRef qlcg_doll_ref(const MacroWorld *home,int faction,uint32_t id) {
    QlcgDollRef ref={.id=id,.plane_x=home->opt.plane_x,.plane_z=home->opt.plane_z};
    if (faction>=0) {
        memcpy(ref.camp_uid,home->factions[faction].uid,sizeof(ref.camp_uid));
        ref.faction_hint=(uint16_t)(faction+1);
    }
    return ref;
}
bool qlcg_doll_index(MacroWorld *place,QlcgDollRef ref,bool add) {
    if (!place) return !add;
    for (size_t i=0;i<place->placed_used;i++) {
        QlcgDollRef *old=&place->placed_refs[i];
        if (old->id!=ref.id || old->plane_x!=ref.plane_x || old->plane_z!=ref.plane_z || strcmp(old->camp_uid,ref.camp_uid)) continue;
        if (!add) *old=place->placed_refs[--place->placed_used];
        return true;
    }
    if (!add) return true;
    int faction=-1;
    if (qlcg_doll_resolve(place,ref,NULL,&faction)) ref.faction_hint=(uint16_t)(faction+1);
    if (place->placed_used==place->placed_capacity) {
        size_t cap=place->placed_capacity?place->placed_capacity*2:4;
        QlcgDollRef *items=realloc(place->placed_refs,cap*sizeof(*items));
        if (!items) return false;
        place->placed_refs=items;place->placed_capacity=cap;
    }
    place->placed_refs[place->placed_used++]=ref;
    return true;
}
bool qlcg_life_index_resident(MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,bool add) {
    return qlcg_doll_index(qlcg_infinite_find(w,r->plane_x,r->plane_z),qlcg_doll_ref(w,f?f->id:-1,r->id),add);
}
void qlcg_doll_unplace(MacroWorld *home,const TerritoryFaction *f,QlcgDollLifeResident *r) {
    if (!r->placed) return;
    qlcg_life_index_resident(home,f,r,false);
    r->placed=false;
    if (f && home->placed_count>0) home->placed_count--;
}
bool qlcg_doll_reindex(MacroWorld *root) {
    size_t count=root->planes?root->planes->count:1;
    for (size_t t=0;t<count;t++) {
        MacroWorld *w=root->planes?root->planes->items[t]:root;
        for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent)
            if (r->placed && !qlcg_life_index_resident(w,NULL,r,true)) return false;
        for (int f=0;w->placed_count && f<w->faction_count;f++) {
            const QlcgDollLifeCamp *c=qlcg_doll_life_camp_at(w,f);
            if (!c) continue;
            for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((c->active_slots&(1u<<i)) && c->residents[i].placed &&
                !qlcg_life_index_resident(w,&w->factions[f],&c->residents[i],true)) return false;
        }
    }
    return true;
}


