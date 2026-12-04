#include "../world/world_lot.h"
#include "../world/world_claims.h"
#include "../world/world_civ_warehouse.h"
#include "doll_life.h"
#include "../world/world_governance.h"
#include "doll_tier.h"
#include "doll_population.h"
#include "systems/world/world_polity.h"
#include "systems/world/surface_stream.h"
#include "doll_affordance.h"
#include "doll_wild.h"
#include "doll_family.h"
#include "doll_caravan.h"
#include "doll_army.h"
#include "doll_watch.h"
#include "doll_social.h"
#include "../world/world_infinite.h"
#include "../world/world_chronicle.h"
#include "../world/climate_season.h"
#include "../world/world_caves.h"
#include "../world/cave_ore.h"
#include "../world/cave_deposits.h"
#include "../world/faction_naming.h"
#include "../world/world_culture.h"
#include "../world/world_settlement.h"
#include "../world/model/buildings/building_model.h"
#include "../calendar/calendar.h"
#include "core/math_util.h"
#include "core/binary.h"
#include "core/i18n.h"
#include "platform/platform.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { LIFE_DAY_MINUTES=1440, LIFE_NEAR_METERS=256, LIFE_MID_METERS=768, LIFE_NEAR_CAMPS=4,
       LIFE_MID_MINUTES=120, LIFE_FAR_MINUTES=1440, LIFE_PARK_GAP=360 };
enum { PRAYER_START=360, PRAYER_END=540, PRAYER_MINUTES=5, PRAYER_WALK_LIMIT=30 };
enum { ENCLOSURE_RANGE=32, ENCLOSURE_SIDES=3 };
static const double life_budget_ms=2.5;
static const double tier_budget_ms[3]={1.5,.7,.3};

typedef struct {
    MacroWorld *home;
    int faction;
    bool keep_materialized;
    uint32_t masks[DOLL_TIER_T9];
    uint32_t movement;
    size_t layout_slot;
    bool crops_checked;
} TierCamp;

typedef struct TierLayout TierLayout;
struct QlcgDollLife {
    QlcgDollLifeCamp *camp[MAX_FACTIONS];
    QlcgDollLifeStats stats;
    double elapsed;
    unsigned tick,cursor[3];
    int64_t last_wild_minute;
    bool wild_ready;
    QlcgWildActive wild_active;
    bool view_ready;
    float view_x,view_z,view_radius;
    QlcgDollEventRules events;
    double real_seconds,classify_at;
    double enclosure_at;
    size_t enclosure_cursor;
    bool enclosure_enabled;
    int64_t classified_hour;
    uint64_t tier_revision;
    unsigned tier_cursor[DOLL_TIER_COUNT];
    uint32_t independent_cursor[4];
    TierCamp *tier_camps;
    size_t tier_camp_count,tier_camp_capacity;
    TierLayout *layouts;
    size_t layout_count,layout_capacity;
    QlcgDollTierCandidate *candidates;
    size_t candidate_count,candidate_capacity;
    QlcgDollViewScope previous_scope;
};

typedef struct {
    int64_t minute;
    int utc_day,day,clock,offset;
} LifeTime;
typedef struct {
    QlcgDollCamp camp;
    const MacroWorld *world;
    RoadPoint origin;
    QlcgDollWatchContext route;
    QlcgCampNavCache *nav;
    QlcgSettlementPart tea;
    int chair_slot;
    float hearth_x,hearth_z,movement;
    uint16_t policies;
    bool has_tea,no_chair,t0_defer_move,tiered;
} LifeLayout;

struct TierLayout {
    LifeLayout layout;
    uint32_t land,work,surface,farms;
    bool nav_ready;
};

static bool clock_minute(double unix_ms,int64_t *minute) {
    double t=floor(unix_ms/60000.0);
    if (!isfinite(t) || t<((double)INT_MIN+1)*LIFE_DAY_MINUTES ||
        t>((double)INT_MAX-2440588)*LIFE_DAY_MINUTES) return false;
    *minute=(int64_t)t;
    return true;
}
int32_t qlcg_doll_game_day(int64_t minute) {
    return (int32_t)(minute/1440-(minute%1440<0));
}

int64_t qlcg_doll_contact_age(const QlcgDollLifeResident *resident,int32_t today) {
    if (!resident || !resident->contact_order) return INT64_MAX;
    int64_t age=(int64_t)today-resident->last_contact_day;
    return age>0?age:0;
}

bool qlcg_doll_record_contact(const MacroWorld *root,QlcgDollRef ref,double unix_ms,QlcgDollContact contact) {
    int64_t minute;
    if (!root || (unsigned)contact>DOLL_CONTACT_FOLLOW || !clock_minute(unix_ms,&minute)) return false;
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

static int minute_of_day(int64_t minute) {
    int t=(int)(minute%LIFE_DAY_MINUTES);
    return t<0?t+LIFE_DAY_MINUTES:t;
}
static LifeTime life_time(const MacroWorld *w,const TerritoryFaction *f,int64_t minute) {
    int offset=qlcg_world_flat(w)||w->circumference<=0?0:qlcg_timezone_offset_min(f->wx,w->circumference);
    int64_t local=minute+offset;
    int clock=minute_of_day(local);
    return (LifeTime){minute,(int)((minute-minute_of_day(minute))/LIFE_DAY_MINUTES),
        (int)((local-clock)/LIFE_DAY_MINUTES),clock,offset};
}
static struct QlcgDollLife *life_state(MacroWorld *w) {
    if (!w->doll_life) w->doll_life=calloc(1,sizeof(*w->doll_life));
    return w->doll_life;
}
static QlcgDollLifeCamp *camp_mutable(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !w->doll_life || !f || !f->active || f->id<0 || f->id>=MAX_FACTIONS) return NULL;
    QlcgDollLifeCamp *camp=w->doll_life->camp[f->id];
    return camp && !memcmp(camp->faction_uid,f->uid,sizeof(f->uid))?camp:NULL;
}

const QlcgDollLifeCamp *qlcg_doll_life_camp(const MacroWorld *w,const TerritoryFaction *f) {
    return camp_mutable(w,f);
}
int qlcg_doll_life_reclaim_count(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgDollLifeCamp *camp=camp_mutable(w,f);
    int count=0;
    for (uint32_t bits=camp?camp->reclaim_slots:0;bits;bits&=bits-1) count++;
    return count;
}
const QlcgDollLifeCamp *qlcg_doll_life_camp_at(const MacroWorld *w,int faction_id) {
    if (!w || faction_id<0 || faction_id>=w->faction_count || faction_id>=MAX_FACTIONS) return NULL;
    return camp_mutable(w,w->factions+faction_id);
}
static bool index_resident(MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,bool add);
static void routine(QlcgDollLifeResident *r);
static void elect_leader(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeResident *best);
static QlcgDollLifeResident *choose_heir(const MacroWorld *w,QlcgDollLifeCamp *camp,
                                       QlcgDollFamilyRef parent,uint32_t leader,const double *durability);
static QlcgDollLifeResident *resident_at(QlcgDollLifeCamp *camp,uint32_t id);
static void tier_age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,uint32_t mask,int64_t minute,
                         bool visible_meals);
static void tier_age_independents(MacroWorld *w,int64_t minute,int band,int first,int last,double deadline,
                                  QlcgDollLifeStats *stats);
static void tier_encounter(MacroWorld *w,QlcgDollRef ref,QlcgDollLifeResident *r,int64_t minute);
static void age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,double start);
static void age_camp_span(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,
                          double start,bool losses_possible);
static QlcgDollLifeResident make_camp_body(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot) {
    uint32_t id;
    do {
        uint32_t serial=++w->factions[f->id].generations;
        id=qlcg_doll_resident_id(f,QLCG_LIFE_RESIDENTS+(int)(serial&0x3fffffff));
    } while (!id || resident_at(camp,id));
    QlcgDollLifeResident r={.id=id,.slot=(uint8_t)slot,.meal_day=INT_MIN,.tea_day=INT_MIN,
        .will=1000,.satiety=600,.energy=800,.social=550,.temperature=37,.seat_slot=-1,.home_slot=-1,
        .last_contact_day=INT32_MIN,.last_sim_minute=w->life_minute,.sim_ready=w->life_clock_ready};
    r.durability=r.max_days=qlcg_doll_lifespan(id);
    qlcg_doll_init_adult(&r);
    return r;
}
void qlcg_doll_repair_links(QlcgDollLifeCamp *camp) {
    QlcgDollLifeResident *chair=resident_at(camp,camp->chair_owner);
    if (!chair || chair->task!=DOLL_LIFE_TEA || !resident_at(camp,chair->partner_id)) camp->chair_owner=0;
    if (!resident_at(camp,camp->guard_owner)) camp->guard_owner=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=&camp->residents[i];
        if (!resident_at(camp,r->partner_id)) {
            int mate=i^1;
            r->partner_id=(camp->active_slots&(1u<<mate))?camp->residents[mate].id:0;
            r->closeness=0;
            if (r->task==DOLL_LIFE_TEA) routine(r);
        }
        if (r->target==DOLL_LIFE_CHAIR && camp->chair_owner!=r->id) routine(r);
    }
}
static void reclaim_pending(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    if (!camp->reclaim_slots) return;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        uint32_t bit=1u<<i;
        if ((camp->reclaim_slots&bit) && qlcg_civ_warehouse_reclaim_inventory(w,f,&camp->residents[i].inventory)) {
            inventory_reset(&camp->residents[i].inventory);
            camp->reclaim_slots&=~bit;
        }
    }
}

static void retire_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot) {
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

void qlcg_doll_life_drop_camp(MacroWorld *w,int faction) {
    if (!w || !w->doll_life || faction<0 || faction>=MAX_FACTIONS) return;
    QlcgDollLifeCamp *camp=w->doll_life->camp[faction];
    if (!camp) return;
    qlcg_camp_nav_free(camp->nav);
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
        qlcg_chronicle_death(w,f,camp->residents+slot,w->life_minute);
    if (job>=0 && fm->occupations[job]) fm->occupations[job]--;
    qlcg_armies_remove_members(w,f->id,1u<<slot);
    retire_resident(w,f,camp,slot);
    camp->active_slots&=~(1u<<slot);
    camp->revision++;
    qlcg_doll_repair_links(camp);
    qlcg_civ_population_changed(w,fm);
    if (!camp->active_slots && camp->bucket_count) qlcg_doll_buckets_expand(w,fm,camp,w->life_minute);
    if (!camp->active_slots) {
        fm->leader_id=0;fm->leader_name[0]=0;
        w->territory_revision++;
    } else if (fm->leader_id && !resident_at(camp,fm->leader_id)) {
        QlcgDollLifeResident *heir=choose_heir(w,camp,parent,0,NULL);
        if (heir) {elect_leader(w,fm,heir);w->territory_revision++;}
    }
}

static void sync_population(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];memcpy(remaining,f->occupations,sizeof(remaining));
    qlcg_doll_buckets_jobs(camp,remaining);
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
    qlcg_caravan_remove(w,camp,(camp->active_slots&~mask),true);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&~mask)&(1u<<i))
        retire_resident(w,f,camp,i);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if ((mask|camp->reclaim_slots)&(1u<<i)) continue;
        QlcgDollLifeResident *r=&camp->residents[i];
        int job=qlcg_doll_next_job(remaining,i);
        if (job<0) continue;
        if (!r->id) *r=make_camp_body(w,f,camp,i);
        r->role=(uint8_t)qlcg_doll_job_role(job);
        remaining[job]--; mask|=1u<<i;
    }
    if (mask!=camp->active_slots) {
        camp->active_slots=mask;
        qlcg_doll_repair_links(camp);
    }
    if (!f->leader_id && mask && camp_mutable(w,f)==camp) {
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (mask&(1u<<i)) {
            elect_leader(w,w->factions+f->id,camp->residents+i);
            w->territory_revision++;
            break;
        }
    }
}
void qlcg_doll_life_sync_population(MacroWorld *w,int faction) {
    TerritoryFaction *f=&w->factions[faction];
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    if (camp) sync_population(w,f,camp);
}
static QlcgDollLifeResident *resident_at(QlcgDollLifeCamp *camp,uint32_t id) {
    if (id) for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&(1u<<i)) && camp->residents[i].id==id) return camp->residents+i;
    return NULL;
}
const QlcgDollLifeResident *qlcg_doll_life_find(const MacroWorld *w,const TerritoryFaction *f,uint32_t id) {
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    return camp?resident_at(camp,id):NULL;
}

static QlcgDollLifeResident *resident_by_faction(const MacroWorld *w,int faction_id,uint32_t id) {
    if (w && faction_id==-1) {
        for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent) if (r->id==id) return r;
        return NULL;
    }
    if (!w || faction_id<0 || faction_id>=w->faction_count || faction_id>=MAX_FACTIONS) return NULL;
    QlcgDollLifeCamp *camp=camp_mutable(w,w->factions+faction_id);
    return camp?resident_at(camp,id):NULL;
}

const Inventory *qlcg_doll_life_inventory(const MacroWorld *w,int faction_id,uint32_t id) {
    const QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    return r?&r->inventory:NULL;
}

static bool copy_name_part(char out[QLCG_DOLL_NAME_BYTES],const char *name) {
    if (!name) return false;
    while (*name) {
        if (isspace((unsigned char)*name)) name++;
        else if (!strncmp(name,"　",3)) name+=3;
        else break;
    }
    size_t length=strlen(name);
    while (length) {
        if (isspace((unsigned char)name[length-1])) length--;
        else if (length>=3 && !memcmp(name+length-3,"　",3)) length-=3;
        else break;
    }
    if (length>=QLCG_DOLL_NAME_BYTES || !qlcg_utf8_valid(name,length)) return false;
    memcpy(out,name,length);
    memset(out+length,0,QLCG_DOLL_NAME_BYTES-length);
    return true;
}

static bool is_leader(const MacroWorld *w,int faction_id,const QlcgDollLifeResident *r) {
    return faction_id>=0 && r->id==w->factions[faction_id].leader_id;
}

static void set_name(MacroWorld *w,int faction_id,QlcgDollLifeResident *r,const char *name) {
    bool leader=is_leader(w,faction_id,r);
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,faction_id);
    if (!*name && (leader || (camp && camp->caravan.leader_id==r->id))) return;
    if (strcmp(r->name,name)) w->doll_importance_revision++;
    if (!r->name[0] && *name && !r->home_bound) r->home_slot=-1;
    if (!*name) r->reputation.fame_xp=r->reputation.infamy_xp=0;
    memcpy(r->name,name,sizeof(r->name));
    if (leader) snprintf(w->factions[faction_id].leader_name,sizeof(r->name),"%s",name);
}

bool qlcg_doll_life_set_name(MacroWorld *w,int faction_id,uint32_t id,const char *name) {
    QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    char given[QLCG_DOLL_NAME_BYTES];
    if (!r || !copy_name_part(given,name)) return false;
    set_name(w,faction_id,r,given);
    if (!qlcg_doll_named(r)) {r->home_bound=false;r->home_cx=0;r->home_cz=0;r->home_part=0;}
    qlcg_doll_family_sync(w,r);
    return true;
}

bool qlcg_doll_life_set_identity(MacroWorld *w,int faction_id,uint32_t id,const char *clan_name,const char *name) {
    QlcgDollLifeResident *r=resident_by_faction(w,faction_id,id);
    char family[QLCG_DOLL_NAME_BYTES],given[QLCG_DOLL_NAME_BYTES];
    if (!r || !copy_name_part(family,clan_name) || !copy_name_part(given,name)) return false;
    if (strcmp(family,r->clan.name)) {
        if (!*family) r->clan=(QlcgDollClan){0};
        else if (!qlcg_doll_found_clan(w,&r->clan,family)) return false;
    }
    set_name(w,faction_id,r,given);
    if (!qlcg_doll_named(r)) {r->home_bound=false;r->home_cx=0;r->home_cz=0;r->home_part=0;}
    qlcg_doll_family_sync(w,r);
    return true;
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

static bool change_job(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,int role) {
    int job=qlcg_doll_job(role);
    if (!r || r->placed || r->controlled || !qlcg_doll_adult(r)) return false;
    int old=qlcg_doll_job(r->role);
    if (old<0 || !f->occupations[old]) return false;
    f->occupations[old]--;f->occupations[job]++;
    r->role=(uint8_t)role;
    if (r->task==DOLL_LIFE_HARVEST || r->task==DOLL_LIFE_MINISTER) routine(r);
    camp->revision++;qlcg_civ_population_changed(w,f);
    return true;
}
bool qlcg_doll_assign_job(MacroWorld *w,int faction,uint32_t id,int role) {
    if (!w || qlcg_doll_job(role)<0 || faction<0 || faction>=w->faction_count || !w->factions[faction].is_player) return false;
    TerritoryFaction *f=w->factions+faction;
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    return camp && change_job(w,f,camp,resident_at(camp,id),role);
}
bool qlcg_doll_appoint_priest(MacroWorld *w,TerritoryFaction *f,double unix_ms) {
    if (f->occupations[DOLL_JOB_PRIEST]) return true;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,f->id,unix_ms);
    if (!camp) return false;
    QlcgDollLifeResident *best=NULL;
    int priority=-1;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots & ~qlcg_doll_away(camp))&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed || !qlcg_doll_adult(r)) continue;
        int score=2*(r->id!=f->leader_id)+(r->role!=DOLL_ROLE_FORAGER);
        if (score>priority) {best=r;priority=score;}
    }
    return best && change_job(w,f,camp,best,DOLL_ROLE_PRIEST);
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
    if (!w || !camp || camp->faction_id<0 || camp->faction_id>=w->faction_count || camp->faction_id>=MAX_FACTIONS) return false;
    const TerritoryFaction *f=w->factions+camp->faction_id;
    if (!f->active || f->id!=camp->faction_id || memcmp(camp->faction_uid,f->uid,sizeof(f->uid))) return false;
    struct QlcgDollLife *state=life_state(w);
    if (!state) return false;
    QlcgDollLifeCamp *copy=malloc(sizeof(*copy));
    if (!copy) return false;
    *copy=*camp;
    copy->nav=NULL;
    copy->last_move_ms=NAN;
    sync_population(w,f,copy);
    if (state->camp[camp->faction_id]) qlcg_camp_nav_free(state->camp[camp->faction_id]->nav);
    free(state->camp[camp->faction_id]);
    state->camp[camp->faction_id]=copy;
    return true;
}
void qlcg_doll_life_free(MacroWorld *w) {
    qlcg_armies_free(w);
    if (!w) return;
    qlcg_caravan_free_sites(w);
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
    for (int i=0;i<MAX_FACTIONS;i++) {
        if (w->doll_life->camp[i]) qlcg_camp_nav_free(w->doll_life->camp[i]->nav);
        free(w->doll_life->camp[i]);
    }
    free(w->doll_life->wild_active.refs);
    free(w->doll_life->layouts);
    free(w->doll_life->tier_camps);free(w->doll_life->candidates);
    free(w->doll_life);
    w->doll_life=NULL;
}
QlcgDollLifeStats qlcg_doll_life_stats(const MacroWorld *w) {
    return w && w->doll_life?w->doll_life->stats:(QlcgDollLifeStats){0};
}

static void layout_for(const MacroWorld *w,const TerritoryFaction *f,LifeLayout *layout) {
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
            layout->route.obstacles[layout->route.obstacle_count++]=(QlcgWatchObstacle){part->x,part->z,half,half};
        } else if (model->kind==QLCG_BUILDING_YARD) {
            float center[2],half[2];
            if (qlcg_settlement_yard_footprint(part,center,half))
                layout->route.obstacles[layout->route.obstacle_count++]=(QlcgWatchObstacle){center[0],center[1],half[0]+.35f,half[1]+.35f};
        }
    }
}

static void sync_chair(QlcgDollLifeCamp *camp,const LifeLayout *layout) {
    float c=layout->camp.cosine,s=layout->camp.sine;
    float x=layout->has_tea?layout->tea.x:11.55f*c+2.25f*s;
    float z=layout->has_tea?layout->tea.z:11.55f*s-2.25f*c;
    if (layout->no_chair || fabsf(x-camp->chair_x)>.35f || fabsf(z-camp->chair_z)>.35f) camp->chair_owner=0;
    camp->chair_x=x;camp->chair_z=z;camp->chair_yaw=layout->has_tea?-layout->tea.yaw:-layout->camp.yaw;
    camp->chair_named=layout->has_tea && qlcg_lot_is_seat(layout->tea.model);
    camp->chair_generated=!layout->has_tea && !layout->no_chair;
}

static int prayer_altar_slot(const LifeLayout *layout) {
    const QlcgCampNavCache *nav=layout->nav;
    if (!nav || nav->altar_slot<0 || nav->altar_slot>=nav->slot_count) return -1;
    const QlcgAffordance *slot=nav->slots+nav->altar_slot;
    return slot->kind==AFF_ALTAR && slot->x==layout->camp.priest_center[0] &&
           slot->z==layout->camp.priest_center[1]?nav->altar_slot:-1;
}

static void sync_nav_usage(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeLayout *layout) {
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
    int altar=(layout->policies&QLCG_FACTION_POLICY_PRAYER) && layout->camp.has_altar?prayer_altar_slot(layout):-1;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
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
static void setup_resident(QlcgDollLifeResident *r,const QlcgDollCamp *layout,LifeTime time,int slot,int rooms) {
    const TerritoryFaction *f=layout->faction;
    *r=(QlcgDollLifeResident){.id=qlcg_doll_resident_id(f,slot),.partner_id=qlcg_doll_resident_id(f,slot^1),
        .slot=(uint8_t)slot,.role=(uint8_t)(slot%QLCG_DOLL_RESIDENTS),.home=(uint8_t)(rooms?slot%rooms:QLCG_SETTLEMENT_PARTS),
        .seat_slot=-1,.home_slot=-1,.meal_day=INT_MIN,.tea_day=INT_MIN,.will=QLCG_LIFE_NEED_MAX,.temperature=37,.satiety=(uint16_t)(580+(slot%12)*21),
        .energy=(uint16_t)(slot==DOLL_ROLE_PATROL?160:900-slot*8),.social=(uint16_t)(280+(slot%12)*22)};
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
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) setup_resident(camp->residents+i,layout,time,i,rooms);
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
    seed_residents(w,&layout,life_time(w,f,camp->last_minute),camp);
}

static QlcgDollLifeCamp *ensure_camp(MacroWorld *w,const TerritoryFaction *f,LifeTime time,const LifeLayout *layout) {
    QlcgDollLifeCamp *existing=camp_mutable(w,f);
    if (existing) return existing;
    QlcgDollLifeCamp *camp=calloc(1,sizeof(*camp));
    if (!camp) return NULL;
    memcpy(camp->faction_uid,f->uid,sizeof(f->uid));
    camp->faction_id=f->id;camp->guard_day=INT_MIN;camp->tier=DOLL_LIFE_DORMANT;
    camp->last_minute=time.minute-1;
    camp->last_move_ms=NAN;
    sync_chair(camp,layout);
    for (int p=0;p<QLCG_CIV_FARMS;p++) camp->crops[p].day=INT_MIN;
    seed_residents(w,&layout->camp,time,camp);
    sync_population(w,f,camp);
    QlcgDollLifeResident *leader=resident_at(camp,f->leader_id);
    if (leader) {
        const char *clan=qlcg_culture_pick_name(w,f,leader->id,true);
        if (clan) qlcg_doll_found_clan(w,&leader->clan,clan);
    }
    if (w->doll_life->camp[f->id]) qlcg_camp_nav_free(w->doll_life->camp[f->id]->nav);
    free(w->doll_life->camp[f->id]);
    w->doll_life->camp[f->id]=camp;
    int64_t elapsed=(int64_t)llround(fmax(0,w->life_days-f->doll_birth_day)*LIFE_DAY_MINUTES);
    if (elapsed && camp->active_slots) {
        age_camp(w,w->factions+f->id,camp,time.minute-elapsed,elapsed,f->doll_birth_day);
    }
    return w->doll_life->camp[f->id];
}

static QlcgDollLifeResident *move_town_resident(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                                 int index,int slot,double unix_ms) {
    QlcgTownResident incoming=f->residents[index];
    QlcgDollLifeResident *r=camp->residents+slot;
    LifeTime time=life_time(w,f,(int64_t)floor(unix_ms/60000.));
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
    setup_resident(r,&layout,time,slot,0);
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
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    if (!camp) {
        if (index==f->additional_residents) {
            int slot=0,core=qlcg_civ_npc_count(w,f)-f->additional_residents;
            while (slot<core && qlcg_doll_resident_id(f,slot)!=id) slot++;
            if (slot==core) return NULL;
        }
        camp=qlcg_doll_roster(w,f->id,unix_ms);
        if (!camp) return NULL;
    }
    QlcgDollLifeResident *known=resident_at(camp,id);
    if (known || index>=f->additional_residents || f->residents[index].id!=id) return known;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (!((camp->active_slots|camp->reclaim_slots)&(1u<<i)))
        return move_town_resident(w,w->factions+f->id,camp,index,i,unix_ms);
    for (int i=QLCG_LIFE_RESIDENTS-1;i>=0;i--) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!(qlcg_doll_away(camp)&(1u<<i)) && !r->family_id && !r->gestation_minutes && qlcg_doll_adult(r) &&
            r->id!=camp->guard_owner && r->id!=camp->chair_owner && !inventory_has_items(&r->inventory) &&
            !qlcg_doll_life_resident_retained(w,f,r))
            return move_town_resident(w,w->factions+f->id,camp,index,i,unix_ms);
    }
    return NULL;
}

QlcgDollLifeCamp *qlcg_doll_roster(MacroWorld *w,int faction,double unix_ms) {
    if (!w || faction<0 || faction>=w->faction_count || !w->factions[faction].active) return NULL;
    TerritoryFaction *f=&w->factions[faction];
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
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
    if (!clock_minute(unix_ms,&minute) || !life_state(w)) return NULL;
    LifeLayout layout;
    layout_for(w,f,&layout);
    return ensure_camp(w,f,life_time(w,f,minute),&layout);
}

QlcgDollLifeResident *qlcg_doll_member(MacroWorld *w,int faction,uint32_t id) {
    return resident_by_faction(w,faction,id);
}

static void add_independent(QlcgDollLifeResident **list,QlcgDollLifeResident *r) {
    while (*list && (*list)->id<r->id) list=&(*list)->next_independent;
    r->next_independent=*list;
    *list=r;
}

static QlcgDollLifeResident *make_independent(MacroWorld *w) {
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
        r=make_independent(w);
        if (!r) return NULL;
        add_independent(&w->independent,r);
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
    if (target && !resident_at(target,resident->id)) {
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
        add_independent(&w->independent,reserve);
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
        if (resident_at(camp,resident->id)) return false;
        QlcgDollRef old=qlcg_doll_ref(w,-1,resident->id),ref=qlcg_doll_ref(w,faction,resident->id);
        MacroWorld *place=qlcg_infinite_find(w,resident->plane_x,resident->plane_z);
        if (resident->controlled && !qlcg_doll_index(place,ref,true)) return false;
        qlcg_doll_index(place,old,false);
        *link=resident->next_independent;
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

static void routine(QlcgDollLifeResident *r) {
    r->task=DOLL_LIFE_ROUTINE;r->resume_task=DOLL_LIFE_ROUTINE;r->reason=DOLL_LIFE_SCHEDULE;
    r->target=DOLL_LIFE_NO_TARGET;r->until_minute=0;r->aid_target=0;
    r->seat_slot=-1;r->nav_count=0;r->nav_index=0;r->walk_arrived=false;
    r->self_meal=0;
}

static void stop_policy_walk(QlcgDollLifeResident *r) {
    r->moving=false;r->nav_count=0;r->nav_index=0;r->walk_arrived=false;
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
static bool deliver(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int plot) {
    QlcgDollLifeHarvest *crop=camp->crops+plot;
    if (!crop->pending || harvest_crew_paused(camp) || !qlcg_civ_economy_credit_harvest(w,f,crop->food,crop->wood,crop->fiber)) return false;
    crop->pending=false;
    camp->harvests++;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->controlled && r->task==DOLL_LIFE_HARVEST && r->work_plot==plot) routine(r);
    }
    return true;
}
bool qlcg_doll_life_offer_harvest(MacroWorld *w,const TerritoryFaction *f,int plot,int day,
                                  int food,int wood,int fiber) {
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    if (!camp || plot<0 || plot>=QLCG_CIV_FARMS || day==INT_MIN || food<0 || wood<0 || fiber<0) return false;
    QlcgDollLifeHarvest *crop=camp->crops+plot;
    if (day<=crop->day) return true;
    if (crop->pending && !deliver(w,f,camp,plot)) return false;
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
static const QlcgFarmPlot *plot_for(const QlcgDollCamp *layout,int plot) {
    for (int i=0;i<layout->plot_count;i++) if (layout->plots[i].plot==plot) return layout->plots+i;
    return NULL;
}
static bool harvest_assigned(const QlcgDollLifeCamp *camp,int plot) {
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if ((camp->active_slots&(1u<<i)) && !r->controlled && r->task==DOLL_LIFE_HARVEST && r->work_plot==plot) return true;
    }
    return false;
}
static uint16_t add_need(int value,int delta) {
    return (uint16_t)qlcg_clampi(value+delta,0,QLCG_LIFE_NEED_MAX);
}
enum { NEED_RATE_UNIT=1200 };
enum { LUNCH_START=690, LUNCH_END=780, DINNER_START=1050, DINNER_END=1120 };

static int need_rate(double gain) {return (int)lround(gain*NEED_RATE_UNIT);}

static int need_phase(int64_t minute,int rate) {
    int phase=(int)(minute%NEED_RATE_UNIT);
    if (phase<0) phase+=NEED_RATE_UNIT;
    return phase*rate%NEED_RATE_UNIT;
}

static int need_delta(int64_t minute,int64_t minutes,int rate) {
    int magnitude=abs(rate);
    int change=(int)((need_phase(minute,magnitude)+minutes*magnitude)/NEED_RATE_UNIT);
    return rate<0?-change:change;
}

static int breakfast_start(const QlcgDollPersonalityProfile *p) {
    return qlcg_clampi(qlcg_doll_personality_wake(p)+15,330,520);
}

static bool dinner_ration(const QlcgDollPersonalityProfile *p) {return p->base.ration_dinner_bias>=0;}

static int snack_start(int bed,bool wild) {
    int start=bed-110;
    return !wild && start<DINNER_END?DINNER_END:start;
}

static bool ration_due(const QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,LifeTime time,bool available) {
    if (!available || r->meal_day==time.day || time.clock<360 || time.clock>=1260 || r->satiety>=960) return false;
    if (r->satiety<=300) return true;
    bool dinner=dinner_ration(p);
    int start=dinner?DINNER_START:LUNCH_START,end=dinner?DINNER_END:LUNCH_END;
    return time.clock>=start && time.clock<end &&
        (r->satiety<=p->base.meal_threshold+160 || time.clock>=start+(dinner?25:45));
}

static void serve_ration(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,int32_t day) {
    r->satiety=QLCG_LIFE_NEED_MAX;
    r->meal_day=day;
    camp->meals++;
    if (camp->active_slots&~(1u<<r->slot)) r->social=add_need(r->social,120);
}

static unsigned self_meal_slot(const QlcgDollPersonalityProfile *p,int clock,bool reserve_ration,bool wild) {
    int bed=qlcg_doll_personality_bed(p,wild);
    if (p->night_snack_threshold && clock>=snack_start(bed,wild) && clock<bed-18-p->meal_extra_minutes)
        return DOLL_SELF_SNACK;
    if (wild) return 0;
    int breakfast=breakfast_start(p);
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
    r->satiety=add_need(r->satiety,gain);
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

static uint8_t claim_self_meal(QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,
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

static int self_meal_duration(const QlcgDollPersonalityProfile *p,uint8_t slot) {
    return slot==DOLL_SELF_SNACK?14+p->meal_extra_minutes:8+(3*p->meal_extra_minutes+2)/5;
}

static bool eat_carried_meal(QlcgDollLifeResident *r,uint8_t slot) {
    if (!inventory_has_items(&r->inventory) || !qlcg_doll_auto_eat(NULL,r,false)) return false;
    r->social=add_need(r->social,slot==DOLL_SELF_SNACK?55:25);
    return true;
}

static void eat_home_meal(QlcgDollLifeResident *r,uint8_t slot) {
    bool snack=slot==DOLL_SELF_SNACK;
    r->satiety=snack?QLCG_LIFE_NEED_MAX:add_need(r->satiety,340);
    r->social=add_need(r->social,snack?55:25);
}

static bool assigned_home(const QlcgDollLifeResident *r) {
    return r->home_bound || r->home<QLCG_SETTLEMENT_PARTS;
}

static void coarse_self_meal(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,
                             LifeTime time,bool ration) {
    uint8_t slot=claim_self_meal(r,p,time,ration,false);
    if (slot && !eat_carried_meal(r,slot) && !r->placed && !(qlcg_doll_away(camp)&(1u<<r->slot)) && assigned_home(r))
        eat_home_meal(r,slot);
}

static void use_minutes(MacroWorld *w,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,LifeTime time,
                        int elapsed,bool ration,bool dormant) {
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    int64_t from=time.minute-elapsed;
    r->satiety=add_need(r->satiety,-need_delta(from,elapsed,need_rate(p->base.satiety_decay)));
    if (r->satiety<=p->base.meal_threshold) {
        qlcg_doll_auto_eat(w,r,true);
        while (r->satiety<=350 && qlcg_doll_auto_eat(w,r,false)) {}
    }
    if (dormant && !r->combat.unconscious) {
        if (ration_due(r,p,time,ration)) serve_ration(camp,r,time.day);
        else coarse_self_meal(camp,r,p,time,ration);
    }
    bool sleeping=r->task!=DOLL_LIFE_MEAL && (r->indoor || (!r->moving && r->routine_state==DOLL_STATE_SLEEP));
    int energy=need_rate(sleeping?4*p->base.sleep_recovery:dormant?p->base.sleep_recovery:-p->base.energy_decay);
    r->energy=add_need(r->energy,need_delta(from,elapsed,energy));
    r->social=add_need(r->social,-need_delta(from,elapsed,need_rate(.25*p->base.social_decay)));
}
static void distant_care(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,int64_t elapsed,
                          uint32_t mask,const LifeLayout *prepared);
static void park_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,bool distant) {
    int64_t elapsed=time.minute-camp->last_minute;
    if (elapsed<0) return;
    bool changed=camp->tier!=DOLL_LIFE_DORMANT;
    bool risk=false;
    camp->tier=DOLL_LIFE_DORMANT;
    bool ration=qlcg_civ_economy_ration(w,f,time.utc_day);
    for (int i=0;i<QLCG_CIV_FARMS;i++) if (deliver(w,f,camp,i)) changed=true;
    if (elapsed) for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->task!=DOLL_LIFE_ROUTINE) r->until_minute+=elapsed;
        if (r->controlled || r->placed) continue;
        int minutes=(int)fmin(LIFE_DAY_MINUTES,(double)elapsed);
        use_minutes(w,camp,r,time,minutes,ration,true);
        if (r->gestation_minutes && qlcg_doll_in_danger(r)) risk=true;
        changed=true;
    }
    if (distant && elapsed) distant_care(w,f,camp,time,elapsed,camp->active_slots,NULL);
    camp->last_minute=time.minute;
    if (changed) camp->revision++;
    if (risk) age_camp_span(w,f,camp,time.minute,0,w->life_days,true);
}
static void start_task(QlcgDollLifeResident *r,QlcgDollLifeTask task,QlcgDollLifeReason reason,
                       QlcgDollLifeTarget target,int64_t until) {
    r->resume_task=r->task;
    r->task=(uint8_t)task;r->reason=(uint8_t)reason;r->target=(uint8_t)target;
    r->until_minute=until;r->moving=true;r->walk_arrived=false;
    r->self_meal=0;
}

static void home_door(const LifeLayout *layout,int home,float *x,float *z) {
    const QlcgSettlementPart *room=layout->camp.parts+home;
    const QlcgSettlementPart *door=NULL;
    for (int i=0;i<layout->camp.part_count;i++)
        if (layout->camp.parts[i].parent==home) {door=layout->camp.parts+i;break;}
    float dx=door?door->x-room->x:room->x;
    float dz=door?door->z-room->z:room->z;
    if (!door && fabsf(dx)+fabsf(dz)<.01f) {dx=layout->hearth_x;dz=layout->hearth_z;}
    float component=fmaxf(fabsf(dx),fabsf(dz));
    float scale=component>.01f?(4.28f*room->scale)/component:0.f;
    *x=room->x+dx*scale;*z=room->z+dz*scale;
}
static void exit_home(const LifeLayout *layout,QlcgDollLifeResident *r) {
    if (layout->nav && r->home_slot>=0 && r->home_slot<layout->nav->slot_count &&
        layout->nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE) {
        const QlcgAffordance *home=layout->nav->slots+r->home_slot;
        r->x=home->entry_x;r->z=home->entry_z;
    } else if (r->home<layout->camp.part_count) home_door(layout,r->home,&r->x,&r->z);
    r->indoor=false;
    r->door_blend=1.f;
}

bool qlcg_doll_can_assign_home(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !qlcg_faction_has_territory(f) || !f->leader_id || f->id<0 || f->id>=w->faction_count ||
        w->factions+f->id!=f || w->active_host.id!=f->leader_id ||
        w->active_host.plane_x!=w->opt.plane_x || w->active_host.plane_z!=w->opt.plane_z ||
        strcmp(w->active_host.camp_uid,f->uid)) return false;
    const QlcgDollLifeResident *leader=resident_by_faction(w,f->id,f->leader_id);
    return leader && leader->controlled;
}

bool qlcg_doll_assign_home(MacroWorld *w,const TerritoryFaction *f,uint32_t id,int cx,int cz,uint16_t part) {
    if (!qlcg_doll_can_assign_home(w,f)) return false;
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    QlcgDollLifeResident *r=resident_at(camp,id);
    if (!r || !qlcg_doll_named(r)) return false;
    QlcgCampNavCache *nav=qlcg_camp_nav_sync(w,f,camp);
    int slot=qlcg_camp_home_at(nav,(QlcgCampHome){cx,cz,part});
    if (slot<0) return false;
    if (r->home_bound && r->home_cx==cx && r->home_cz==cz && r->home_part==part) {
        r->home_slot=slot;
        return true;
    }
    if (!r->placed && !r->controlled) {
        if (r->indoor) {
            LifeLayout layout;
            layout_for(w,f,&layout);
            layout.nav=nav;
            if (r->home_slot<0 && r->home_bound)
                r->home_slot=qlcg_camp_home_at(nav,(QlcgCampHome){r->home_cx,r->home_cz,r->home_part});
            exit_home(&layout,r);
            qlcg_camp_nav_release_slot(nav,r->home_slot,r->id);
        }
        r->nav_count=r->nav_index=0;
        r->moving=r->walk_arrived=false;
    }
    qlcg_camp_bind_home(nav,slot,r);
    camp->revision++;
    return true;
}

static bool walk_to(const LifeLayout *layout,QlcgDollLifeResident *r,float x,float z,float yaw) {
    r->walk_arrived=false;
    if (r->indoor) exit_home(layout,r);
    r->walk_x=x;r->walk_z=z;r->walk_yaw=yaw;
    bool deferred=layout->tiered?qlcg_doll_tier_moves_continuously(r):
        layout->t0_defer_move && r->pipe_tier==DOLL_PIPE_T0;
    float dx=x-r->x,dz=z-r->z,d2=dx*dx+dz*dz;
    if (d2<=(deferred?.22f*.22f:1e-6f)) {
        r->x=x;r->z=z;r->yaw=yaw;r->nav_count=0;r->moving=false;
        return true;
    }
    if (!r->nav_count || hypotf(r->nav_x[r->nav_count-1]-x,r->nav_z[r->nav_count-1]-z)>.35f) {
        if (!layout->tiered || r->movement_tier<=DOLL_TIER_T2 ||
            r->movement_tier==DOLL_TIER_T4 || r->movement_tier==DOLL_TIER_T5) {
            r->nav_count=(uint8_t)qlcg_camp_nav_route(layout->nav,r->x,r->z,x,z,r->nav_x,r->nav_z,8);
            r->nav_index=0;
        }
    } else {
        r->nav_x[r->nav_count-1]=x;r->nav_z[r->nav_count-1]=z;
    }
    if (deferred) {
        r->moving=layout->tiered && r->movement_tier==DOLL_TIER_T4?r->nav_count>0:true;
        return false;
    }
    if (layout->tiered && r->movement_tier==DOLL_TIER_T5 && layout->nav && r->nav_index<r->nav_count) {
        r->x=r->nav_x[r->nav_index];r->z=r->nav_z[r->nav_index];
        r->moving=++r->nav_index<r->nav_count;
        if (!r->moving) {r->nav_count=r->nav_index=0;r->yaw=yaw;}
        return !r->moving;
    }
    float remaining=layout->movement*qlcg_doll_leg_speed(&r->combat)*qlcg_doll_resident_profile(r)->base.move_speed;
    remaining*=qlcg_road_speed_at(layout->world,layout->origin.x+r->x,layout->origin.z+r->z);
    if (!r->energy) remaining*=0.65f;
    else if (r->energy<200) remaining*=0.85f;
    if (!qlcg_doll_adult(r)) remaining=fminf(remaining*.55f,2.f);
    else if(r->task==DOLL_LIFE_ROUTINE && r->routine_state==DOLL_STATE_RUN) remaining*=1.6f;
    r->moving=true;
    for (int step=0;step<8;step++) {
        float wx=r->nav_index<r->nav_count?r->nav_x[r->nav_index]:x;
        float wz=r->nav_index<r->nav_count?r->nav_z[r->nav_index]:z;
        float nx=wx,nz=wz;
        QlcgDollWatchContext obs=layout->route;
        if (layout->nav && layout->nav->obs_count>0) {
            obs.obstacle_count=qlcg_camp_nav_obstacles_near(layout->nav,r->x,r->z,8.f,
                obs.obstacles,QLCG_WATCH_OBSTACLES);
        }
        bool direct=qlcg_doll_detour(&obs,r->x,r->z,wx,wz,&nx,&nz);
        float dx=nx-r->x,dz=nz-r->z,distance=hypotf(dx,dz);
        if (distance>.001f && remaining<distance) {
            r->x+=dx*remaining/distance;r->z+=dz*remaining/distance;
            r->yaw=atan2f(dx,dz);
            break;
        }
        r->x=nx;r->z=nz;
        if (direct) {
            if (r->nav_index+1<r->nav_count) {r->nav_index++;remaining=fmaxf(0.f,remaining-distance);continue;}
            r->moving=false;r->yaw=yaw;r->nav_count=0;break;
        }
        if (distance<=.001f || remaining<=distance) break;
        remaining-=distance;
    }
    return !r->moving;
}

static void release_work(const LifeLayout *layout,QlcgDollLifeResident *r) {
    const QlcgCampNavCache *nav=layout->nav;
    int index=r->work_lease-1;
    if(nav && index>=0 && index<nav->slot_count) {
        const QlcgAffordance *slot=nav->slots+index;
        if(r->work_approach>=2 && slot->work_door) {
            const QlcgAffordance *door=nav->slots+slot->work_door-1;
            if(door->sealed_entrance) {
                r->x=door->entry_x;r->z=door->entry_z;
                r->moving=false;r->nav_count=r->nav_index=0;
            }
        }
        qlcg_camp_nav_release_slot(layout->nav,index,r->id);
    }
    r->work_lease=0;r->work_approach=0;r->work.active=false;
}

static const QlcgAffordance *resident_work(const QlcgCampNavCache *nav,const QlcgDollLifeResident *r) {
    int index=r->work_lease-1;
    if(!nav || index<0 || index>=nav->slot_count) return NULL;
    const QlcgAffordance *slot=nav->slots+index;
    if(!slot->capacity || (slot->kind!=AFF_WORKBENCH && slot->kind!=AFF_FIELD_WORK)) return NULL;
    return slot;
}

static bool walk_to_work(const LifeLayout *layout,QlcgDollLifeResident *r,QlcgAffordanceKind kind,int plot) {
    QlcgCampNavCache *nav=layout->nav;
    if(!nav || (kind==AFF_WORKBENCH && !nav->workbench_count)) {
        release_work(layout,r);
        return false;
    }
    const QlcgAffordance *slot=resident_work(nav,r);
    if(!slot || slot->kind!=kind || (plot>=0 && slot->part_idx!=plot) ||
       !qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id)) {
        release_work(layout,r);
        int index=kind==AFF_FIELD_WORK?
            qlcg_camp_find_field_work(nav,plot,r->x,r->z,r->id):
            qlcg_camp_find_slot(nav,kind,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f);
        if(index<0 || !qlcg_camp_nav_mark_used(nav,index,r->id)) return false;
        r->work_lease=index+1;
        slot=nav->slots+index;
    }
    r->work.active=false;
    r->routine_state=DOLL_STATE_WALK;
    if(slot->work_door && r->work_approach<2) {
        const QlcgAffordance *door=nav->slots+slot->work_door-1;
        if(r->work_approach==0) {
            if(!walk_to(layout,r,door->entry_x,door->entry_z,-door->yaw) ||
               hypotf(r->x-door->entry_x,r->z-door->entry_z)>.22f) return true;
            r->work_approach=1;
        }
        if(door->sealed_entrance) {
            r->x=door->x;r->z=door->z;
            r->moving=false;r->nav_count=r->nav_index=0;
        } else if(!walk_to(layout,r,door->x,door->z,-door->yaw) ||
                  hypotf(r->x-door->x,r->z-door->z)>.22f) return true;
        r->work_approach=2;
    }
    if(r->work_approach<3 && hypotf(r->x-slot->x,r->z-slot->z)>.22f &&
       !walk_to(layout,r,slot->entry_x,slot->entry_z,slot->yaw)) return true;
    r->work_approach=3;
    if(walk_to(layout,r,slot->x,slot->z,slot->yaw) &&
       hypotf(r->x-slot->x,r->z-slot->z)<=.22f &&
       qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id)) {
        r->routine_state=kind==AFF_WORKBENCH?DOLL_STATE_CRAFT:DOLL_STATE_WORK;
        r->work=(QlcgDollWorkPose){
            .active=true,.has_foot_y=slot->work_has_foot_y,.foot_y=slot->work_foot_y,
            .terrain_target=slot->work_terrain_target,
            .has_model_base=slot->work_has_model_base,.flat_model_base=slot->work_flat_model_base,
            .base_dx=slot->work_base_dx,.base_dz=slot->work_base_dz,
            .dx=slot->work_dx,.height=slot->work_height,.dz=slot->work_dz
        };
    }
    return true;
}
static bool resident_has_room(const LifeLayout *layout,const QlcgDollLifeResident *r) {
    if (!assigned_home(r)) return false;
    if (layout->nav) return layout->nav->home_count && ((r->home_slot>=0 && r->home_slot<layout->nav->slot_count &&
        layout->nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE) ||
        qlcg_camp_find_slot(layout->nav,AFF_RABBIT_HOLE,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f)>=0);
    if (r->home>=layout->camp.part_count) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(layout->camp.parts[r->home].model);
    return model && model->kind==QLCG_BUILDING_ROOM;
}

static bool mine_for_territory(MacroWorld *w,const TerritoryFaction *f,const QlcgCaveVisit *visit,CavePoint feet) {
    int element=qlcg_doll_cave_mine_element(w,visit,feet);
    if (element<0) return false;
    bool coal=visit->ore_kind==CAVE_ORE_COAL;
    const char *id=visit->ore_kind==CAVE_ORE_COPPER?"ore.copper":"ore.iron";
    bool credited=coal?qlcg_civ_energy_change(w,f,CAVE_COAL_ENERGY):qlcg_civ_stock_change(w,f,CIV_RARE_ITEM,id,1);
    if (!credited) return false;
    if (qlcg_cave_deposit_take_element(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z,
                                      (unsigned)element)) return true;
    if (coal) qlcg_civ_energy_change(w,f,-CAVE_COAL_ENERGY);
    else qlcg_civ_stock_change(w,f,CIV_RARE_ITEM,id,-1);
    return false;
}

static bool mason_can_leave(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp,
                            const QlcgDollLifeResident *r) {
    if (r->role!=DOLL_ROLE_MASON || r->task!=DOLL_LIFE_ROUTINE || r->id==camp->guard_owner ||
        !qlcg_doll_adult(r) || qlcg_doll_work_blocked(r)) return false;
    const QlcgConstructionCrew *crew=qlcg_civ_construction_crew(w,f);
    return !crew || !(crew->slots&(1u<<r->slot));
}

static bool cave_resident(MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp,const LifeLayout *layout,
                          QlcgDollLifeResident *r,LifeTime time,bool storm,bool working) {
    if (!r->cave_mode) return false;
    if ((r->cave_mode==DOLL_CAVE_SHELTER && !storm) ||
        (r->cave_mode==DOLL_CAVE_MINE && (!working || !mason_can_leave(w,f,camp,r))))
        r->cave_mode=DOLL_CAVE_EXIT;
    const QlcgCaveVisit *visit=&r->cave_visit;
    if (r->cave_surface!=w->surface_revision || r->cave_delta!=w->delta_version) {
        r->cave_surface=w->surface_revision;r->cave_delta=w->delta_version;
        if (!qlcg_cave_visit_valid(w,visit)) r->cave_mode=DOLL_CAVE_EXIT;
    }
    if (r->cave_mode==DOLL_CAVE_MINE && qlcg_doll_cave_mine_depleted(w,visit))
        r->cave_mode=DOLL_CAVE_EXIT;
    bool exiting=r->cave_mode==DOLL_CAVE_EXIT;
    if (!r->cave_entered) {
        if (exiting) {r->cave_mode=DOLL_CAVE_NONE;return false;}
        float x=visit->points[0].x-f->wx,z=visit->points[0].z-f->wz;
        if (!qlcg_world_flat(w) && w->circumference>0) x=remainderf(x,w->circumference);
        if (!walk_to(layout,r,x,z,r->yaw)) return true;
        r->cave_entered=true;
    }
    float distance=layout->movement*qlcg_doll_leg_speed(&r->combat);
    float next=qlcg_clampf(r->cave_distance+(exiting?-distance:distance),0,visit->length);
    CavePoint point;
    if (!qlcg_cave_visit_pose(w,visit,next/visit->length,&point)) {
        r->cave_feet=false;r->indoor=false;r->cave_entered=false;r->cave_mode=DOLL_CAVE_NONE;
        r->x=visit->points[0].x-f->wx;r->z=visit->points[0].z-f->wz;
        if (!qlcg_world_flat(w) && w->circumference>0) r->x=remainderf(r->x,w->circumference);
        return false;
    }
    float x=point.x-f->wx,z=point.z-f->wz;
    if (!qlcg_world_flat(w) && w->circumference>0) x=remainderf(x,w->circumference);
    if (hypotf(x-r->x,z-r->z)>.01f) r->yaw=atan2f(x-r->x,z-r->z);
    r->x=x;r->z=z;r->cave_y=point.y;r->cave_feet=true;
    r->moving=exiting?next>.001f:next<visit->length-.001f;
    r->indoor=!r->moving && r->cave_mode==DOLL_CAVE_SHELTER;
    r->routine_state=r->moving?DOLL_STATE_WALK:r->cave_mode==DOLL_CAVE_MINE?DOLL_STATE_CRAFT:DOLL_STATE_IDLE;
    if (f->is_player && (next!=r->cave_distance || !r->cave_distance))
        qlcg_cave_discover_at(w,point.x,point.y+1.2f,point.z);
    if (!r->moving && exiting) {
        r->cave_feet=false;r->cave_entered=false;r->cave_mode=DOLL_CAVE_NONE;
        return true;
    }
    if (r->cave_mode==DOLL_CAVE_MINE && next>=visit->length) {
        float dx=visit->ore_point.x-point.x,dz=visit->ore_point.z-point.z;
        if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
        if (fabsf(dx)+fabsf(dz)>.01f) r->yaw=atan2f(dx,dz);
        if (r->cave_distance<visit->length || storm) r->cave_until=time.minute+30;
        if (time.minute>=r->cave_until) {
            if (mine_for_territory(w,f,visit,point)) {
                r->last_mine_day=time.day;r->mined=true;
            }
            r->cave_mode=DOLL_CAVE_EXIT;
        }
    }
    r->cave_distance=next;
    return true;
}

static bool pick_cave(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                      QlcgDollLifeResident *r,int64_t minute,bool mine) {
    const QlcgCaveVisit *candidate=&camp->cave_candidate;
    if (mine && candidate->count && qlcg_doll_cave_mine_depleted(w,candidate))
        camp->cave_search_minute=minute;
    if (minute>=camp->cave_search_minute || camp->cave_search_minute-minute>30) {
        camp->cave_search_minute=minute+30;
        camp->cave_candidate.count=0;
        bool known=mine && w->opt.play_mode==PLAY_MODE_SURVIVAL;
        qlcg_cave_find_visit(w,f->wx,f->wz,mine?96.f:64.f,mine,known,false,&camp->cave_candidate);
    }
    if (!camp->cave_candidate.count || (camp->cave_candidate.ore_kind!=CAVE_ORE_NONE)!=mine) return false;
    r->cave_visit=camp->cave_candidate;
    r->cave_mode=mine?DOLL_CAVE_MINE:DOLL_CAVE_SHELTER;
    r->cave_distance=0;r->cave_entered=false;
    r->cave_surface=w->surface_revision;r->cave_delta=w->delta_version;
    return true;
}
static void sleep_inside(const LifeLayout *layout,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r) {
    if (!assigned_home(r)) {
        r->moving=false;r->indoor=false;r->routine_state=DOLL_STATE_SLEEP;return;
    }
    int hole=layout->nav && layout->nav->home_count?qlcg_camp_resolve_home(layout->nav,camp,r):-1;
    if (hole>=0) {
        const QlcgAffordance *hs=layout->nav->slots+hole;
        if (!r->indoor && !walk_to(layout,r,hs->entry_x,hs->entry_z,hs->yaw)) return;
        r->x=hs->x;r->z=hs->z;
        r->indoor=true;r->moving=false;r->door_blend=1.f;r->routine_state=DOLL_STATE_SLEEP;
        qlcg_camp_nav_mark_used(layout->nav,hole,r->id);
        return;
    }
    if(r->home>=layout->camp.part_count || !resident_has_room(layout,r)) {
        r->moving=false;r->indoor=false;r->routine_state=DOLL_STATE_SLEEP;return;
    }
    if (!r->indoor) {
        float x,z;home_door(layout,r->home,&x,&z);
        if (!walk_to(layout,r,x,z,r->yaw)) return;
    }
    r->x=layout->camp.parts[r->home].x;r->z=layout->camp.parts[r->home].z;
    r->indoor=true;r->moving=false;r->door_blend=1.f;r->routine_state=DOLL_STATE_SLEEP;
}
static bool sample_daily_routine(const QlcgDollCamp *layout,QlcgDollLifeResident *r,int role,LifeTime time,
                                 bool guard,QlcgDollSample *sample) {
    int shift=0;
    if (!guard && role!=DOLL_ROLE_PRIEST && qlcg_doll_adult(r)) {
        const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
        if (time.clock<500) shift=360-qlcg_doll_personality_wake(p);
        else if (time.clock>=1140) shift=1260-qlcg_doll_personality_bed(p,false);
    }
    return qlcg_doll_sample_resident(layout,r->slot,role,r->id,(time.minute+shift)*60000.0,time.offset,sample);
}

static void act_routine(const LifeLayout *layout,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                        const QlcgDollSample *sample,LifeTime time,bool guard) {
    r->routine_motion=sample->motion;
    if (sample->indoor || (sample->state==DOLL_STATE_WATCH && !guard && !sample->motion)) {
        sleep_inside(layout,camp,r);
        return;
    }
    float lane=sample->state==DOLL_STATE_CRAFT?0:((float)(r->slot%12/QLCG_DOLL_RESIDENTS)-1.5f)*.85f;
    float x=sample->x-lane*layout->camp.sine,z=sample->z+lane*layout->camp.cosine;
    r->routine_state=(uint8_t)sample->state;
    if (!guard && r->role!=DOLL_ROLE_PRIEST && r->task==DOLL_LIFE_ROUTINE && qlcg_doll_adult(r)) {
        const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
        int run_window=(65*p->camp_run_minutes+50)/100;
        if (sample->moving && sample->state==DOLL_STATE_WALK && (run_window || p->base.move_speed>=1.12f)) {
            r->routine_state=DOLL_STATE_RUN;
        } else if (run_window && (sample->state==DOLL_STATE_CAMPFIRE || sample->state==DOLL_STATE_IDLE) &&
                   r->energy>=p->base.rest_threshold+90 && (time.clock+r->slot)%30<run_window) {
            float side=(time.clock/30+r->slot)%2?1.f:-1.f;
            x+=side*layout->camp.cosine*2*p->base.roam_radius;
            z+=side*layout->camp.sine*2*p->base.roam_radius;
            r->routine_state=DOLL_STATE_RUN;
        }
    }
    bool arrived=walk_to(layout,r,x,z,sample->yaw);
    if (arrived && r->routine_state==DOLL_STATE_RUN) r->routine_state=(uint8_t)sample->state;
    if (!arrived && sample->state==DOLL_STATE_CRAFT) r->routine_state=DOLL_STATE_WALK;
    if (!arrived) r->routine_motion=0;
}

static void guard_schedule(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time) {
    if (time.clock>=360 && time.clock<1260) {
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
            if (!camp->residents[i].controlled && camp->residents[i].task==DOLL_LIFE_SHIFT)
                routine(camp->residents+i);
        camp->guard_owner=0;
        return;
    }
    int day=time.day-(time.clock<360);
    QlcgDollLifeResident *guard=resident_at(camp,camp->guard_owner);
    if (!guard || guard->controlled || guard->placed || guard->role==DOLL_ROLE_PRIEST ||
        qlcg_doll_work_blocked(guard) || camp->guard_day!=day) {
        if (guard && !guard->controlled && guard->task==DOLL_LIFE_SHIFT) routine(guard);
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
    if (guard->energy>=qlcg_doll_resident_profile(guard)->base.rest_threshold) return;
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
    start_task(guard,DOLL_LIFE_REST,DOLL_LIFE_TIRED,DOLL_LIFE_HOME,time.minute+75);
    int shift_end=(time.clock<360?360:1800)-time.clock;
    start_task(cover,DOLL_LIFE_SHIFT,DOLL_LIFE_COVER,DOLL_LIFE_WATCH_POST,time.minute+shift_end);
    camp->guard_owner=cover->id;
    camp->shifts++;
}
static bool tea_possible(const QlcgDollLifeResident *r,LifeTime time) {
    return r && r->durability>0 && !r->controlled && !r->placed && !r->combat.unconscious && !r->physiology_rest &&
        r->role!=DOLL_ROLE_PRIEST && !qlcg_doll_work_blocked(r) &&
        qlcg_doll_adult(r) && r->task==DOLL_LIFE_ROUTINE &&
        r->tea_day!=time.day && r->energy>=330 && r->satiety>=160;
}
static void choose_task(QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r,
                        LifeTime time,bool ration,bool working) {
    if (r->task!=DOLL_LIFE_ROUTINE || r->id==camp->guard_owner) return;
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    if (r->energy<p->base.rest_threshold || r->physiology_rest) {
        start_task(r,DOLL_LIFE_REST,DOLL_LIFE_TIRED,DOLL_LIFE_HOME,time.minute+75);
        return;
    }
    if (ration_due(r,p,time,ration)) {
        start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,DOLL_LIFE_HEARTH,time.minute+12+p->meal_extra_minutes);
        return;
    }
    uint8_t slot=claim_self_meal(r,p,time,ration,false);
    if (slot) {
        bool carried=eat_carried_meal(r,slot);
        if (carried || resident_has_room(layout,r)) {
            start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,carried?DOLL_LIFE_NO_TARGET:DOLL_LIFE_HOME,
                       time.minute+self_meal_duration(p,slot));
            r->moving=!carried;r->self_meal=slot;
            return;
        }
    }
    if (r->role==DOLL_ROLE_GATHER && working) {
        for (int i=0;i<QLCG_CIV_FARMS;i++) if (camp->crops[i].pending && plot_for(&layout->camp,i) &&
            !harvest_assigned(camp,i)) {
            r->work_plot=(uint8_t)i;
            start_task(r,DOLL_LIFE_HARVEST,DOLL_LIFE_CROP_READY,DOLL_LIFE_FIELD,time.minute+8);
            return;
        }
    }
    if (time.clock<780 || time.clock>=1200 || r->social>p->base.tea_threshold || !tea_possible(r,time)) return;
    QlcgDollLifeResident *partner=resident_at(camp,r->partner_id);
    if (!tea_possible(partner,time) || partner->partner_id!=r->id || partner->id==camp->guard_owner) return;
    if (!layout->no_chair && !camp->chair_owner && (!camp->chair_named || qlcg_doll_named(r)) &&
        (layout->chair_slot<0 || qlcg_camp_nav_mark_used(layout->nav,layout->chair_slot,r->id))) {
        camp->chair_owner=r->id;r->seat_slot=-1;partner->seat_slot=-1;
        start_task(r,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_CHAIR,time.minute+24);
        start_task(partner,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_TEA_TABLE,time.minute+24);
        return;
    }
    if (!layout->nav) return;
    int s1=qlcg_camp_find_seat(layout->nav,qlcg_doll_named(r),r->x,r->z,r->id);
    if (s1<0) return;
    const QlcgAffordance *a1=layout->nav->slots+s1;
    if (camp->chair_owner && hypotf(a1->x-camp->chair_x,a1->z-camp->chair_z)<.35f) return;
    qlcg_camp_nav_mark_used(layout->nav,s1,r->id);
    int s2=qlcg_camp_find_seat(layout->nav,qlcg_doll_named(partner),a1->x,a1->z,partner->id);
    if (s2>=0 && (s2==s1 || (camp->chair_owner &&
        hypotf(layout->nav->slots[s2].x-camp->chair_x,layout->nav->slots[s2].z-camp->chair_z)<.35f)))
        s2=-1;
    if (s2>=0) qlcg_camp_nav_mark_used(layout->nav,s2,partner->id);
    r->seat_slot=s1;partner->seat_slot=s2;
    start_task(r,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_TEA_TABLE,time.minute+24);
    start_task(partner,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_TEA_TABLE,time.minute+24);
}
static void finish_tea(MacroWorld *w,QlcgDollLifeCamp *camp,const TerritoryFaction *f,
                       QlcgDollLifeResident *r,QlcgDollLifeResident *mate,LifeTime time) {
    if (r->partner_id!=mate->id || mate->partner_id!=r->id) return;
    if (w->doll_tiered && (r->tea_day==time.day || mate->tea_day==time.day)) return;
    r->social=add_need(r->social,(int)lround(500.*qlcg_doll_resident_profile(r)->base.tea_social_gain));
    mate->social=add_need(mate->social,(int)lround(500.*qlcg_doll_resident_profile(mate)->base.tea_social_gain));
    r->closeness=add_need(r->closeness,130);mate->closeness=add_need(mate->closeness,130);
    r->tea_day=mate->tea_day=time.day;
    camp->teas++;
    if (r->closeness>=520 && mate->closeness>=520 && !r->gestation_minutes && !mate->gestation_minutes &&
        qlcg_civ_npc_count(w,f)<QLCG_LIFE_RESIDENTS) {
        QlcgDollRef first=qlcg_doll_ref(w,camp->faction_id,r->id),second=qlcg_doll_ref(w,camp->faction_id,mate->id);
        if (!qlcg_doll_conceive(w,first,second)) qlcg_doll_conceive(w,second,first);
    }
}
static void tea_step(MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r,LifeTime time) {
    if (r->id==camp->chair_owner && camp->chair_named && !qlcg_doll_named(r)) camp->chair_owner=0;
    bool chair_pair=(camp->chair_owner && (r->id==camp->chair_owner || r->partner_id==camp->chair_owner));
    QlcgDollLifeResident *mate=resident_at(camp,r->partner_id);
    if (!mate || mate->controlled || mate->task!=DOLL_LIFE_TEA || (r->target==DOLL_LIFE_CHAIR && r->id!=camp->chair_owner)) {
        if (r->id==camp->chair_owner) camp->chair_owner=0;
        routine(r);
        return;
    }
    if (chair_pair) {
        bool owner=r->id==camp->chair_owner;
        float x=camp->chair_x,z=camp->chair_z,yaw=camp->chair_yaw;
        if (!owner) {x+=QLCG_LIFE_TEA_COMPANION_M*sinf(yaw);z+=QLCG_LIFE_TEA_COMPANION_M*cosf(yaw);yaw+=QLCG_PI;}
        bool approaching=r->moving || r->walk_arrived;
        if (walk_to(layout,r,x,z,yaw) && approaching) r->until_minute=time.minute+24;
        if (!owner || time.minute<r->until_minute || time.minute<mate->until_minute) return;
        if (!r->moving && !mate->moving) finish_tea(w,camp,layout->camp.faction,r,mate,time);
        else if (time.minute-r->until_minute<75) return;
        camp->chair_owner=0;
        routine(r);routine(mate);
        return;
    }
    float x=0,z=0,yaw=0;
    if (layout->nav && r->seat_slot>=0 && r->seat_slot<layout->nav->slot_count &&
        layout->nav->slots[r->seat_slot].perm==AFF_PERM_NAMED_ONLY && !qlcg_doll_named(r)) r->seat_slot=-1;
    if (layout->nav && r->seat_slot>=0 && r->seat_slot<layout->nav->slot_count) {
        const QlcgAffordance *s=layout->nav->slots+r->seat_slot;
        x=s->x;z=s->z;yaw=s->yaw;
        qlcg_camp_nav_mark_used(layout->nav,r->seat_slot,r->id);
    } else if (layout->nav && mate->seat_slot>=0 && mate->seat_slot<layout->nav->slot_count) {
        const QlcgAffordance *s=layout->nav->slots+mate->seat_slot;
        yaw=s->yaw+QLCG_PI;
        x=s->x+QLCG_LIFE_TEA_COMPANION_M*sinf(s->yaw);
        z=s->z+QLCG_LIFE_TEA_COMPANION_M*cosf(s->yaw);
    } else {
        routine(r);routine(mate);return;
    }
    bool approaching=r->moving || r->walk_arrived;
    if (walk_to(layout,r,x,z,yaw) && approaching) r->until_minute=time.minute+24;
    bool leader=r->seat_slot>=0 && (mate->seat_slot<0 || r->id<mate->id);
    if (!leader || time.minute<r->until_minute || time.minute<mate->until_minute) return;
    if (!r->moving && !mate->moving) finish_tea(w,camp,layout->camp.faction,r,mate,time);
    else if (time.minute-r->until_minute<75) return;
    routine(r);routine(mate);
}
static void harvest_step(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                          QlcgDollLifeResident *r,LifeTime time) {
    if (!camp->crops[r->work_plot].pending) {release_work(layout,r);routine(r);return;}
    const QlcgFarmPlot *plot=plot_for(&layout->camp,r->work_plot);
    if (r->target==DOLL_LIFE_FIELD && plot) {
        bool approaching=!r->work.active;
        if (!walk_to_work(layout,r,AFF_FIELD_WORK,r->work_plot)) {
            r->moving=false;r->nav_count=r->nav_index=0;r->routine_state=DOLL_STATE_IDLE;
            if (time.minute-r->until_minute>=150) {release_work(layout,r);routine(r);}
            return;
        }
        if(!r->work.active) {
            if (time.minute-r->until_minute>=150) {release_work(layout,r);routine(r);}
            return;
        }
        if (approaching) r->until_minute=time.minute+8;
        if (time.minute<r->until_minute) return;
        release_work(layout,r);
        r->target=DOLL_LIFE_GRANARY;r->moving=true;
        return;
    }
    release_work(layout,r);
    r->target=DOLL_LIFE_GRANARY;
    if (walk_to(layout,r,layout->hearth_x,layout->hearth_z,r->yaw)) {
        deliver(w,f,camp,r->work_plot);
    }
}
static void advance_child(QlcgDollLifeResident *r,const LifeLayout *layout,LifeTime time) {
    bool night=time.clock<420 || time.clock>=1140;
    if (night || r->age_days<.45*QLCG_DOLL_YEAR_DAYS) {
        r->moving=false;
        r->routine_state=night?DOLL_STATE_SLEEP:DOLL_STATE_WATCH;
        return;
    }
    float angle=((time.clock/40+r->slot)%4)*QLCG_PI*.5f;
    float distance=r->age_days<2.3*QLCG_DOLL_YEAR_DAYS?1.5f:2.8f;
    walk_to(layout,r,layout->hearth_x+distance*cosf(angle),layout->hearth_z+distance*sinf(angle),-angle);
    r->routine_state=r->moving?DOLL_STATE_WALK:DOLL_STATE_WATCH;
}

static bool local_position(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,float *x,float *z) {
    if (!r->placed) {*x=r->x;*z=r->z;return true;}
    if (r->plane_x!=w->opt.plane_x || r->plane_z!=w->opt.plane_z) return false;
    *x=r->wx-f->wx;*z=r->wz-f->wz;
    if (!qlcg_world_flat(w) && w->circumference>0) *x=remainderf(*x,w->circumference);
    return true;
}
static bool owns_position(const MacroWorld *w,const TerritoryFaction *f,float x,float z) {
    QlcgCivTerritory land;
    return isfinite(x) && isfinite(z) &&
        qlcg_civ_territory_at(w,(int)floorf(x/CHUNK_SIZE),(int)floorf(z/CHUNK_SIZE),&land) &&
        land.type && land.owner==w && land.faction==f;
}

static void resume_territory_care(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    if (!w->placed_count) return;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&~qlcg_doll_away(camp))&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->placed || r->controlled || r->combat.unconscious ||
            (r->role!=DOLL_ROLE_PRIEST && !qlcg_doll_work_blocked(r))) continue;
        float x,z;
        if (!local_position(w,f,r,&x,&z)) continue;
        int cx=f->cx+(int)floorf(x/CHUNK_SIZE+.5f),cz=f->cz+(int)floorf(z/CHUNK_SIZE+.5f);
        QlcgCivTerritory land;
        if (!qlcg_civ_territory_at(w,cx,cz,&land) || land.owner!=w || land.faction!=f) continue;
        qlcg_doll_unplace(w,f,r);
        r->x=x;r->z=z;r->indoor=false;r->moving=false;
    }
}
static bool recovery_step(const MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r) {
    if (r->task==DOLL_LIFE_RECOVER && !layout->camp.has_altar) r->target=DOLL_LIFE_NO_TARGET;
    if (!qlcg_doll_work_blocked(r)) {
        if (r->task==DOLL_LIFE_RECOVER) routine(r);
        return false;
    }
    if (r->id==camp->guard_owner) camp->guard_owner=0;
    if (r->id==camp->chair_owner) camp->chair_owner=0;
    r->task=DOLL_LIFE_RECOVER;r->reason=DOLL_LIFE_LOW_CONDITION;
    r->target=layout->camp.has_altar?DOLL_LIFE_ALTAR:DOLL_LIFE_NO_TARGET;
    r->aid_target=0;r->routine_state=DOLL_STATE_IDLE;r->moving=false;
    if (layout->camp.has_altar && !qlcg_lot_on_altar(w,layout->camp.faction,r->x,r->z))
        walk_to(layout,r,layout->camp.priest_center[0],layout->camp.priest_center[1],r->yaw);
    return true;
}
static void priest_step(MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                       QlcgDollLifeResident *priest,LifeTime time) {
    const TerritoryFaction *f=layout->camp.faction;
    QlcgDollLifeResident *patient=NULL;
    float nearest=INFINITY,goal_x=0,goal_z=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        bool attending=priest->aid_target==r->id;
        if (r==priest || r->will>=(attending?DOLL_PRIEST_AID_END:900)) continue;
        float x,z;
        if (!local_position(w,f,r,&x,&z)) continue;
        float distance=hypotf(x-priest->x,z-priest->z);
        if (distance>DOLL_PRIEST_SCAN_M || (!attending && distance>=nearest)) continue;
        if (r->indoor && !r->placed) {
            if (layout->nav && r->home_slot>=0 && r->home_slot<layout->nav->slot_count) {
                x=layout->nav->slots[r->home_slot].entry_x;z=layout->nav->slots[r->home_slot].entry_z;
            } else if (r->home<layout->camp.part_count) home_door(layout,r->home,&x,&z);
        }
        patient=r;nearest=distance;goal_x=x;goal_z=z;
        if (attending) break;
    }
    if (!patient) {
        routine(priest);
        QlcgDollSample sample;
        if (qlcg_doll_sample_resident(&layout->camp,priest->slot,priest->role,priest->id,time.minute*60000.,time.offset,&sample))
            act_routine(layout,camp,priest,&sample,time,false);
        return;
    }
    bool continuing=priest->task==DOLL_LIFE_MINISTER && priest->aid_target==patient->id && !priest->moving;
    int64_t previous=w->doll_tiered && priest->until_minute?priest->until_minute:camp->last_minute;
    if (w->doll_tiered) priest->until_minute=time.minute;
    priest->task=DOLL_LIFE_MINISTER;priest->reason=DOLL_LIFE_LOW_WILL;priest->target=DOLL_LIFE_RESIDENT;
    priest->aid_target=patient->id;
    float dx=goal_x-priest->x,dz=goal_z-priest->z,d=hypotf(dx,dz);
    if (d>DOLL_PRIEST_REACH_M || priest->indoor) {
        float margin=d>1?1/d:0;
        walk_to(layout,priest,goal_x-dx*margin,goal_z-dz*margin,atan2f(dx,dz));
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
            routine(priest);
        }
    }
}
static void distant_care(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,int64_t elapsed,
                          uint32_t mask,const LifeLayout *prepared) {
    LifeLayout layout;
    bool ready=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&mask)&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->placed || r->controlled || r->combat.unconscious ||
            (r->role!=DOLL_ROLE_PRIEST && r->task!=DOLL_LIFE_RECOVER && !qlcg_doll_work_blocked(r)) ||
            inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) continue;
        if (!ready) {
            if (prepared) layout=*prepared;
            else layout_for(w,f,&layout);
            layout.nav=NULL;layout.tiered=false;
            layout.movement=(float)fmin(768,elapsed*2.4);
            ready=true;
        }
        if (!recovery_step(w,camp,&layout,r) && r->role==DOLL_ROLE_PRIEST) priest_step(w,camp,&layout,r,time);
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

static bool coarse_prayer_body(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    return r->tier_ready && (r->sim_tier==DOLL_TIER_T6 || r->sim_tier==DOLL_TIER_T7) && prayer_body(r) &&
        !inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player);
}

static int prayer_batch_start(const QlcgDollLifeResident *r) {
    return PRAYER_START+(r->slot/QLCG_ALTAR_CAPACITY)*PRAYER_MINUTES;
}

static bool sample_coarse_prayer(const MacroWorld *w,const TerritoryFaction *f,const LifeLayout *layout,
                                 QlcgDollLifeResident *r,LifeTime time) {
    int start=prayer_batch_start(r);
    if (!(layout->policies&QLCG_FACTION_POLICY_PRAYER) || !layout->camp.has_altar || time.clock<PRAYER_START ||
        time.clock>=start+PRAYER_MINUTES || (r->prayer.completed && r->prayer.day==time.day) ||
        !coarse_prayer_body(w,f,r)) return false;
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

static void finish_prayer(QlcgDollLifeResident *r,int32_t day) {
    r->prayer.completed=true;r->prayer.day=day;
}

static void leave_prayer(const LifeLayout *layout,QlcgDollLifeResident *r) {
    if (!r->prayer.place) return;
    if (layout) qlcg_camp_nav_release_slot(layout->nav,prayer_altar_slot(layout),r->id);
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
    int altar=prayer_altar_slot(layout);
    for (int i=0;i<QLCG_ALTAR_CAPACITY;i++) if (!(reserved&(1u<<i)))
        return (altar<0 || qlcg_camp_nav_mark_used(layout->nav,altar,r->id))?(uint8_t)(i+1):0;
    return 0;
}

static bool morning_prayer(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                           const LifeLayout *layout,QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (!(layout->policies&QLCG_FACTION_POLICY_PRAYER) || !layout->camp.has_altar || camp->tier!=DOLL_LIFE_NEAR ||
        time.clock<PRAYER_START || time.clock>=PRAYER_END || prayed_today(r,time) ||
        (r->prayer.blocked && r->prayer.blocked_day==time.day) || !prayer_body(r) ||
        (r->role!=DOLL_ROLE_PRIEST && qlcg_doll_adult(r) &&
         ration_due(r,qlcg_doll_resident_profile(r),time,ration)) ||
        (camp->cave_storm && !resident_has_room(layout,r)) || !owns_position(w,f,f->wx+r->x,f->wz+r->z)) {
        leave_prayer(layout,r);
        return false;
    }
    if (!r->prayer.place) {
        if (camp->chair_owner==r->id) camp->chair_owner=0;
        routine(r);
        stop_policy_walk(r);
        r->routine_state=DOLL_STATE_IDLE;
        r->prayer.place=reserve_prayer_place(layout,camp,r);
        if (!r->prayer.place) return true;
        r->prayer.until_minute=time.minute+PRAYER_WALK_LIMIT;
    }
    float ax=layout->camp.priest_center[0],az=layout->camp.priest_center[1];
    float x=ax+(r->prayer.place==1?-.55f:.55f),z=az;
    if (!qlcg_lot_on_altar(w,f,x,z)) x=ax;
    if (r->prayer.arrived && (r->indoor || hypotf(x-r->x,z-r->z)>.45f ||
                             r->prayer.until_minute-time.minute>PRAYER_MINUTES)) {
        r->prayer.arrived=false;r->prayer.until_minute=time.minute+PRAYER_WALK_LIMIT;
    }
    if (r->prayer.arrived && time.minute>=r->prayer.until_minute) {
        finish_prayer(r,time.day);
        leave_prayer(layout,r);
        return false;
    }
    if (!r->prayer.arrived && time.minute>=r->prayer.until_minute) {
        r->prayer.blocked=true;r->prayer.blocked_day=time.day;
        leave_prayer(layout,r);
        return false;
    }
    if (!r->prayer.arrived && walk_to(layout,r,x,z,atan2f(ax-x,az-z)) &&
        qlcg_lot_on_altar(w,f,r->x,r->z)) {
        r->prayer.arrived=true;r->prayer.until_minute=time.minute+PRAYER_MINUTES;
    }
    r->routine_state=r->prayer.arrived?DOLL_STATE_IDLE:DOLL_STATE_WALK;
    return true;
}

static void advance_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                             QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (r->combat.unconscious ||
        inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) {
        leave_prayer(layout,r);release_work(layout,r);
        r->moving=false;
        return;
    }
    if (r->cave_mode || qlcg_doll_work_blocked(r)) leave_prayer(layout,r);
    bool storm=camp->cave_storm;
    if (cave_resident(w,f,camp,layout,r,time,storm,time.clock>=420 && time.clock<1080) ||
        recovery_step(w,camp,layout,r) || morning_prayer(w,f,camp,layout,r,time,ration)) {
        release_work(layout,r);return;
    }
    if (r->role==DOLL_ROLE_PRIEST) {release_work(layout,r);priest_step(w,camp,layout,r,time);return;}
    if (!qlcg_doll_adult(r)) {release_work(layout,r);advance_child(r,layout,time);return;}
    QlcgDollSample sample;
    bool guard=r->id==camp->guard_owner;
    int schedule_role=guard?DOLL_ROLE_PATROL:r->role;
    if (!sample_daily_routine(&layout->camp,r,schedule_role,time,guard,&sample)) return;
    if (guard && sample.state==DOLL_STATE_WATCH && r->task==DOLL_LIFE_ROUTINE) {
        float x,z;
        if (qlcg_governance_watch_position(w,f,r->slot,&x,&z)) {
            sample.x=qlcg_camp_wrap_dx(w,x);sample.z=z;
        }
    }
    bool working=sample.state==DOLL_STATE_WORK || (time.clock>=420 && time.clock<1080);
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    bool night=time.clock<qlcg_doll_personality_wake(p) || time.clock>=qlcg_doll_personality_bed(p,false);
    if (!night) choose_task(camp,layout,r,time,ration,working);
    if(r->task==DOLL_LIFE_ROUTINE && (sample.state==DOLL_STATE_WORK || sample.state==DOLL_STATE_CRAFT) &&
       r->id!=camp->guard_owner && !(layout->camp.builder_slots&(1u<<r->slot)) &&
       !qlcg_doll_work_blocked(r)) {
        bool gather=r->role==DOLL_ROLE_GATHER;
        bool craft=r->role==DOLL_ROLE_PROCESS || r->role==DOLL_ROLE_CARPENTER || r->role==DOLL_ROLE_MASON;
        if(layout->nav && (gather || craft)) {
            if(walk_to_work(layout,r,gather?AFF_FIELD_WORK:AFF_WORKBENCH,-1)) return;
            sample.state=DOLL_STATE_IDLE;
            sample.x=r->x;sample.z=r->z;sample.yaw=r->yaw;
        }
    }
    if(r->task!=DOLL_LIFE_HARVEST) release_work(layout,r);
    if (w->cave_geology && r->task==DOLL_LIFE_ROUTINE && camp->tier==DOLL_LIFE_NEAR && r->id!=camp->guard_owner &&
        !sample.indoor && !qlcg_doll_work_blocked(r)) {
        bool mine=!storm && working && (!r->mined || r->last_mine_day!=time.day) && mason_can_leave(w,f,camp,r);
        if (((storm && !resident_has_room(layout,r)) || mine) && pick_cave(w,f,camp,r,time.minute,mine)) {
            cave_resident(w,f,camp,layout,r,time,storm,working);
            return;
        }
    }
    switch (r->task) {
    case DOLL_LIFE_REST: {
        bool approaching=r->moving || r->walk_arrived;
        sleep_inside(layout,camp,r);
        if (!r->moving && approaching) r->until_minute=time.minute+75;
        if (!r->moving && r->energy>=p->base.wake_threshold && time.minute>=r->until_minute) routine(r);
        break;
    }
    case DOLL_LIFE_MEAL: {
        if (r->self_meal) {
            if (r->target==DOLL_LIFE_HOME) {
                if (night || !assigned_home(r) || time.minute-r->until_minute>=120) {routine(r);break;}
                bool arriving=r->moving || r->walk_arrived;
                sleep_inside(layout,camp,r);
                if (!r->indoor) break;
                if (arriving) {
                    r->walk_arrived=false;
                    r->until_minute=time.minute+self_meal_duration(p,r->self_meal);
                }
                if (time.minute<r->until_minute) break;
                eat_home_meal(r,r->self_meal);
            }
            if (time.minute>=r->until_minute || night) routine(r);
            break;
        }
        if (r->meal_day==time.day) {routine(r);break;}
        float angle=r->slot*(QLCG_TAU/QLCG_LIFE_RESIDENTS);
        bool approaching=r->moving || r->walk_arrived;
        bool arrived=walk_to(layout,r,layout->hearth_x+cosf(angle)*1.35f,layout->hearth_z+sinf(angle)*1.35f,-angle-QLCG_PI*.5f);
        if (arrived && approaching) r->until_minute=time.minute+12+p->meal_extra_minutes;
        if (arrived && time.minute>=r->until_minute && ration) {
            serve_ration(camp,r,time.day);
            routine(r);
        } else if (time.minute-r->until_minute>=120) routine(r);
        break;
    }
    case DOLL_LIFE_TEA:
        tea_step(w,camp,layout,r,time);
        break;
    case DOLL_LIFE_HARVEST:
        harvest_step(w,f,camp,layout,r,time);
        break;
    case DOLL_LIFE_SHIFT:
    case DOLL_LIFE_ROUTINE:
        act_routine(layout,camp,r,&sample,time,guard);
        break;
    default:
        routine(r);
        break;
    }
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

static void classify_camp_residents(const MacroWorld *w,const TerritoryFaction *f,
                                    QlcgDollLifeCamp *camp,int camp_tier,
                                    const QlcgDollViewScope *scope) {
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->placed) continue;
        if (camp_tier==DOLL_LIFE_DORMANT) {
            r->pipe_tier=DOLL_PIPE_T3;
            r->seat_slot=r->home_slot=-1;r->nav_count=r->nav_index=0;r->walk_arrived=false;
            r->work_lease=0;r->work_approach=0;r->work.active=false;
        } else if (camp_tier==DOLL_LIFE_MID) {
            r->pipe_tier=DOLL_PIPE_T2;
        } else if (scope && scope->active) {
            float wx=f->wx+r->x,wz=f->wz+r->z;
            float dx=qlcg_camp_wrap_dx(w,wx-scope->cam_x),dz=wz-scope->cam_z;
            float d2=dx*dx+dz*dz;
            r->pipe_tier=(d2<=scope->view_radius_m*scope->view_radius_m &&
                (d2<=32.f*32.f || qlcg_doll_in_frustum(scope,scope->cam_x+dx,wz)))
                ? DOLL_PIPE_T0 : DOLL_PIPE_T1;
        } else {
            r->pipe_tier=DOLL_PIPE_T1;
        }
    }
}

static void materialize_camp_residents(QlcgCampNavCache *nav,QlcgDollLifeCamp *camp,LifeTime time,uint32_t mask) {
    if (!nav || !camp) return;
    bool night=time.clock<360 || time.clock>=1260;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(mask&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed) continue;
        r->nav_count=0;r->nav_index=0;
        if (night && r->id!=camp->guard_owner && nav->home_count && assigned_home(r)) {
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

static void step_t0_camp(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                         const QlcgDollViewScope *scope,float dt,uint32_t mask) {
    if (!w || !f || !camp || dt<=0) return;
    bool tiered=scope && scope->tiered;
    QlcgCampNavCache *nav=camp->nav?camp->nav:qlcg_camp_nav_sync(w,f,camp);
    float cdt=fminf(dt,.1f);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!((mask&camp->active_slots)&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed || r->combat.unconscious ||
            (tiered?!qlcg_doll_tier_moves_continuously(r):r->pipe_tier!=DOLL_PIPE_T0)) continue;
        if(r->work_lease && nav && (nav->territory_revision!=w->territory_revision ||
            nav->surface_revision!=w->surface_revision || nav->construction_revision!=w->construction_revision ||
            nav->farms_revision!=qlcg_civ_farms_revision(w))) {
            nav=qlcg_camp_nav_sync(w,f,camp);
        }
        if(r->work_lease && (!resident_work(nav,r) || !qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id))) {
            qlcg_camp_nav_release_slot(nav,r->work_lease-1,r->id);
            r->work_lease=0;r->work_approach=0;r->work.active=false;
            r->moving=false;r->nav_count=r->nav_index=0;r->routine_state=DOLL_STATE_IDLE;
        }
        if (r->door_blend>0 && !r->indoor) r->door_blend=fmaxf(0.f,r->door_blend-cdt*2.85f);
        if (r->indoor || !r->moving) continue;
        float speed=2.4f*qlcg_doll_trait_dexterity(r->id)*qlcg_doll_leg_speed(&r->combat)*
                    qlcg_doll_resident_profile(r)->base.move_speed;
        speed*=qlcg_road_speed_at(w,f->wx+r->x,f->wz+r->z);
        if (!r->energy) speed*=0.65f;
        else if (r->energy<200) speed*=0.85f;
        if (!qlcg_doll_adult(r)) speed=fminf(speed*.55f,2.f);
        else if (r->task==DOLL_LIFE_ROUTINE && r->routine_state==DOLL_STATE_RUN) speed*=1.6f;
        float gx=r->nav_count>0 && r->nav_index<r->nav_count?r->nav_x[r->nav_index]:r->walk_x;
        float gz=r->nav_count>0 && r->nav_index<r->nav_count?r->nav_z[r->nav_index]:r->walk_z;
        float nx=gx,nz=gz;
        QlcgDollWatchContext obs={0};
        if (nav && (!tiered || r->movement_tier==DOLL_TIER_T0 || r->movement_tier==DOLL_TIER_T4))
            obs.obstacle_count=qlcg_camp_nav_obstacles_near(nav,r->x,r->z,6.f,obs.obstacles,QLCG_WATCH_OBSTACLES);
        bool direct=obs.obstacle_count?qlcg_doll_detour(&obs,r->x,r->z,gx,gz,&nx,&nz):true;
        float dx=nx-r->x,dz=nz-r->z,d=hypotf(dx,dz);
        float vx=d>.001f?(dx/d)*speed:0.f,vz=d>.001f?(dz/d)*speed:0.f;
        float cd_x=scope?qlcg_camp_wrap_dx(w,f->wx+r->x-scope->cam_x):0.f;
        float cd_z=scope?(f->wz+r->z-scope->cam_z):0.f;
        if ((!tiered || r->movement_tier<=DOLL_TIER_T1) && hypotf(cd_x,cd_z)<=96.f) {
            for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) {
                if (j==i || !(camp->active_slots&(1u<<j))) continue;
                const QlcgDollLifeResident *o=camp->residents+j;
                if (o->indoor || o->placed) continue;
                float ox=r->x-o->x,oz=r->z-o->z,od=hypotf(ox,oz);
                if (od>.001f && od<.72f) {
                    float rep=(.72f-od)/.72f*1.4f;
                    vx+=(ox/od)*rep;vz+=(oz/od)*rep;
                }
            }
        }
        float step=fminf(d,hypotf(vx,vz)*cdt);
        if (d>.001f && (step<d || r->nav_index+1<r->nav_count)) {
            float vmag=hypotf(vx,vz);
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
            if (direct && r->nav_index+1<r->nav_count && hypotf(gx-r->x,gz-r->z)<=.35f) r->nav_index++;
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

static void step_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int tier,
                      LifeTime time,double unix_ms,const QlcgDollViewScope *scope) {
    if (camp) {
        sync_population(w,f,camp);
        resume_territory_care(w,f,camp);
    }
    if (tier==DOLL_LIFE_DORMANT) {
        if (camp) {
            if (camp->nav) {qlcg_camp_nav_free(camp->nav);camp->nav=NULL;}
            camp->last_move_ms=unix_ms;
            park_camp(w,f,camp,time,true);
            if (!camp_mutable(w,f)) return;
            classify_camp_residents(w,f,camp,tier,scope);
            if (!f->is_player && camp_mutable(w,f) &&
                qlcg_civ_faction_attention(w,f,0,0,false)==CIV_ATTN_DISTANT) {
                for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
                    QlcgDollLifeResident *r=camp->residents+i;
                    if (!r->placed && inventory_has_items(&r->inventory) && !qlcg_doll_life_resident_retained(w,f,r))
                        qlcg_civ_warehouse_reclaim_inventory(w,f,&r->inventory);
                }
            }
        }
        return;
    }
    if (camp && time.minute<camp->last_minute) return;
    LifeLayout layout;layout_for(w,f,&layout);
    if (!camp) camp=ensure_camp(w,f,time,&layout);
    if (!camp) return;
    uint8_t prev_tier=camp->tier;
    double last_move=isfinite(camp->last_move_ms)?camp->last_move_ms:camp->last_minute*60000.0;
    if (camp->tier==tier && unix_ms<=last_move) return;
    layout.movement=(float)fmin(96.0,fmax(0,(unix_ms-last_move)/60000.0)*2.4);
    camp->last_move_ms=unix_ms;
    sync_chair(camp,&layout);
    if(w->lots || camp->lot_furnishings) {
        camp->lot_furnishings=w->lots!=NULL;
        int rooms=0;
        while (rooms<layout.camp.part_count) {
            const QlcgBuildingModel *model=qlcg_lot_model(layout.camp.parts[rooms].model);
            if (!model || model->kind!=QLCG_BUILDING_ROOM) break;
            rooms++;
        }
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
            camp->residents[i].home=(uint8_t)(rooms?i%rooms:QLCG_SETTLEMENT_PARTS);
    }
    if (camp->tier==DOLL_LIFE_DORMANT || time.minute-camp->last_minute>LIFE_PARK_GAP) {
        park_camp(w,f,camp,time,false);
        if (!camp_mutable(w,f)) return;
    }
    camp->tier=(uint8_t)tier;
    if (tier==DOLL_LIFE_NEAR) {
        layout.nav=qlcg_camp_nav_sync(w,f,camp);
        if (layout.nav) {
            sync_nav_usage(w,f,camp,&layout);
            if (prev_tier>=DOLL_LIFE_MID) materialize_camp_residents(layout.nav,camp,time,camp->active_slots);
        }
    }
    classify_camp_residents(w,f,camp,tier,scope);
    layout.t0_defer_move=(tier==DOLL_LIFE_NEAR && scope && scope->active);
    if (!camp->cave_weather_ready || camp->cave_weather_minute!=time.minute) {
        bool storm=w->cave_geology && qlcg_doll_cave_weather(w,f->cx,f->cz,time.minute,NULL);
        if (storm!=camp->cave_storm) camp->cave_search_minute=time.minute;
        camp->cave_storm=storm;
        camp->cave_weather_minute=time.minute;camp->cave_weather_ready=true;
    }
    int elapsed=(int)(time.minute-camp->last_minute);
    bool ration=qlcg_civ_economy_ration(w,f,time.utc_day);
    bool risk=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!(camp->active_slots&(1u<<i))) continue;
        if (r->controlled || r->placed) {
            if (r->task!=DOLL_LIFE_ROUTINE) r->until_minute+=elapsed;
            continue;
        }
        use_minutes(w,camp,r,time,elapsed,ration,!qlcg_doll_adult(r) || r->role==DOLL_ROLE_PRIEST);
        if (r->gestation_minutes && qlcg_doll_in_danger(r)) risk=true;
    }
    if (risk) {
        age_camp_span(w,f,camp,time.minute,0,w->life_days,true);
        if (!camp_mutable(w,f)) return;
    }
    guard_schedule(w,f,camp,time);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
        if ((camp->active_slots&(1u<<i)) && !camp->residents[i].controlled && !camp->residents[i].placed)
            advance_resident(w,f,camp,&layout,camp->residents+i,time,ration);
    camp->last_minute=time.minute;
    camp->revision++;
}

static double faction_distance_sq(const MacroWorld *w,const TerritoryFaction *f,int cx,int cz) {
    double x=(double)f->cx-cx,z=(double)f->cz-cz;
    if (!qlcg_world_flat(w) && w->equator_chunks>0) x=remainder(x,w->equator_chunks);
    return (x*x+z*z)*((double)CHUNK_SIZE*CHUNK_SIZE);
}

static void update_wild_worlds(MacroWorld *world,const QlcgWildView *view,QlcgWildActive *active) {
    active->count=0;
    size_t count=world->planes?world->planes->count:1;
    for (size_t i=0;i<count;i++) {
        MacroWorld *home=world->planes?world->planes->items[i]:world;
        if ((!home->placed_count && !home->independent) || !home->life_clock_ready) continue;
        struct QlcgDollLife *state=life_state(home);
        if (!state) continue;
        int64_t minute=home->life_minute;
        int64_t elapsed=state->wild_ready && minute>state->last_wild_minute?minute-state->last_wild_minute:0;
        state->last_wild_minute=minute;state->wild_ready=true;
        qlcg_wild_update(home,view,minute,elapsed,view->scope?active:NULL);
    }
}

void qlcg_doll_life_prepare_frame(MacroWorld *w) {
    if (!w) return;
    w->doll_tiered=true;
    for (size_t i=0;w->planes && i<w->planes->count;i++) w->planes->items[i]->doll_tiered=true;
}

static bool save_tier_camp(struct QlcgDollLife *state,MacroWorld *home,int faction,bool keep_materialized) {
    if (state->tier_camp_count==state->tier_camp_capacity) {
        size_t cap=state->tier_camp_capacity?state->tier_camp_capacity*2:32;
        if (cap>SIZE_MAX/sizeof(*state->tier_camps)) return false;
        TierCamp *list=realloc(state->tier_camps,cap*sizeof(*list));
        if (!list) return false;
        state->tier_camps=list;state->tier_camp_capacity=cap;
    }
    state->tier_camps[state->tier_camp_count++]=(TierCamp){
        .home=home,.faction=faction,.keep_materialized=keep_materialized};
    return true;
}

static bool save_tier_candidate(struct QlcgDollLife *state,QlcgDollTierCandidate candidate) {
    if (state->candidate_count==state->candidate_capacity) {
        size_t cap=state->candidate_capacity?state->candidate_capacity*2:128;
        if (cap>SIZE_MAX/sizeof(*state->candidates)) return false;
        QlcgDollTierCandidate *list=realloc(state->candidates,cap*sizeof(*list));
        if (!list) return false;
        state->candidates=list;state->candidate_capacity=cap;
    }
    state->candidates[state->candidate_count++]=candidate;
    return true;
}

static bool same_target(QlcgDollRef a,QlcgDollRef b) {
    return (!a.id && !b.id) || qlcg_doll_ref_equal(&a,&b);
}

static const MacroWorld *encounter_position(const MacroWorld *home,int faction,const QlcgDollLifeResident *r,
                                            float *x,float *z);

static bool enclosure_loaded(const MacroWorld *w,const QlcgDollViewScope *scope,float x,float z) {
    const RegionData *region=scope->region;
    float wx=scope->cam_x+qlcg_camp_wrap_dx(w,x-scope->cam_x);
    return region && isfinite(wx) && isfinite(z) &&
        qlcg_region_chunk_at(region,wx-region->center_x,z-region->center_z,NULL,NULL);
}

static const TerritoryFaction *enclosure_owner(const MacroWorld *w,const QlcgDollViewScope *scope,
                                                QlcgDollRef ref,float *x,float *z) {
    MacroWorld *home;
    int faction;
    const QlcgDollLifeResident *r=qlcg_doll_resolve(w,ref,&home,&faction);
    if (!r || r->durability<=0 || r->indoor || r->cave_feet || (!r->placed && r->needs_placement) ||
        encounter_position(home,faction,r,x,z)!=w || !enclosure_loaded(w,scope,*x,*z)) return NULL;
    QlcgCivTerritory land;
    if (!qlcg_civ_territory_at(w,(int)floorf(*x/CHUNK_SIZE),(int)floorf(*z/CHUNK_SIZE),&land) ||
        !land.type || land.owner!=w || !(qlcg_faction_policy_effective(w,land.faction)&QLCG_FACTION_POLICY_EXCLUSION) ||
        (faction>=0 && qlcg_polity_friendly(w,w,land.faction,home,home->factions+faction))) return NULL;
    return land.faction;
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
    return owns_position(w,f,*gx,*gz) && enclosure_loaded(w,scope,*gx,*gz);
}

static void assign_enclosure(const MacroWorld *w,const QlcgDollViewScope *scope,QlcgDollRef target) {
    float x,z;
    const TerritoryFaction *f=enclosure_owner(w,scope,target,&x,&z);
    QlcgDollLifeCamp *camp=camp_mutable(w,f);
    if (!camp) return;
    uint32_t available=0;
    unsigned taken=0;
    uint32_t active=camp->active_slots&~qlcg_doll_away(camp);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (active&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->enclosure_target.id) {
            if (qlcg_doll_ref_equal(&r->enclosure_target,&target)) taken|=1u<<r->enclosure_side;
            continue;
        }
        float wx=f->wx+r->x,wz=f->wz+r->z;
        if (enclosure_resident(w,f,r) && hypotf(qlcg_camp_wrap_dx(w,wx-x),wz-z)<=ENCLOSURE_RANGE &&
            enclosure_loaded(w,scope,wx,wz) && owns_position(w,f,wx,wz)) available|=1u<<i;
    }
    for (unsigned side=0;available && side<ENCLOSURE_SIDES;side++) {
        float gx,gz;
        if ((taken&(1u<<side)) || !enclosure_stand(w,f,scope,x,z,side,&gx,&gz)) continue;
        float distance=INFINITY;
        int chosen=-1;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (available&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            float d=hypotf(qlcg_camp_wrap_dx(w,f->wx+r->x-gx),f->wz+r->z-gz);
            if (d<distance) {chosen=i;distance=d;}
        }
        if (chosen<0) continue;
        camp->residents[chosen].enclosure_target=target;
        camp->residents[chosen].enclosure_side=(uint8_t)side;
        available&=~(1u<<chosen);
    }
}

static void find_enclosures(const MacroWorld *w,const QlcgDollViewScope *scope,struct QlcgDollLife *state,double deadline) {
    if (!state->enclosure_enabled || !scope->active || !scope->region || !state->candidate_count ||
        state->real_seconds<state->enclosure_at || qlcg_now_ms()>=deadline) return;
    state->enclosure_at=state->real_seconds+.25;
    size_t count=state->candidate_count,at=state->enclosure_cursor%count;
    for (size_t checked=0;checked<count && qlcg_now_ms()<deadline;checked++) {
        const QlcgDollTierCandidate *candidate=state->candidates+at;
        if (candidate->loaded) assign_enclosure(w,scope,candidate->ref);
        if (++at==count) at=0;
    }
    state->enclosure_cursor=at;
}

static void leave_enclosure(QlcgDollLifeResident *r) {
    if (!r->enclosure_target.id) return;
    r->enclosure_target=(QlcgDollRef){0};
    if (!r->controlled && !r->placed) stop_policy_walk(r);
}

static bool enclosure_step(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                           const QlcgDollViewScope *scope,QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (!r->enclosure_target.id) return false;
    float x,z,gx,gz;
    float wx=f->wx+r->x,wz=f->wz+r->z;
    if (r->enclosure_side>=ENCLOSURE_SIDES || !(layout->policies&QLCG_FACTION_POLICY_EXCLUSION) ||
        !enclosure_resident(w,f,r) || ration_due(r,qlcg_doll_resident_profile(r),time,ration) || !owns_position(w,f,wx,wz) ||
        enclosure_owner(w,scope,r->enclosure_target,&x,&z)!=f ||
        hypotf(qlcg_camp_wrap_dx(w,wx-x),wz-z)>ENCLOSURE_RANGE ||
        !enclosure_stand(w,f,scope,x,z,r->enclosure_side,&gx,&gz)) {
        leave_enclosure(r);
        return false;
    }
    leave_prayer(layout,r);
    if (r->task!=DOLL_LIFE_ROUTINE && r->task!=DOLL_LIFE_SHIFT) {
        if (camp->chair_owner==r->id) camp->chair_owner=0;
        routine(r);
    }
    bool arrived=walk_to(layout,r,qlcg_camp_wrap_dx(w,gx-f->wx),gz-f->wz,atan2f(x-gx,z-gz));
    r->routine_state=arrived?DOLL_STATE_IDLE:DOLL_STATE_WALK;
    return true;
}

static uint64_t tier_input_revision(const QlcgDollTierView *view) {
    const MacroWorld *w=view->view_world;
    uint64_t revision=qlcg_doll_family_revision();
    size_t count=w->planes?w->planes->count:1;
    for (size_t i=0;i<count;i++) {
        const MacroWorld *home=w->planes?w->planes->items[i]:w;
        revision=revision*31+home->territory_revision;
        revision=revision*31+home->doll_contact_order;
        revision=revision*31+home->doll_importance_revision;
        revision=revision*31+home->caravan_revision;
    }
    revision=revision*31+view->host.id;
    revision=revision*31+qlcg_hash_str(view->host.camp_uid);
    revision=revision*31+(uint32_t)view->host.plane_x;
    revision=revision*31+(uint32_t)view->host.plane_z;
    return revision*31+view->host_is_leader;
}

static void classify_tier_camps(MacroWorld *world,const QlcgDollTierView *view,
                                struct QlcgDollLife *state,int64_t minute,bool deep) {
    const QlcgDollViewScope *s=view->scope;
    state->tier_camp_count=state->candidate_count=0;
    state->enclosure_enabled=false;
    size_t planes=world->planes?world->planes->count:1;
    for (size_t p=0;p<planes;p++) {
        MacroWorld *home=world->planes?world->planes->items[p]:world;
        for (int i=0;home->opt.artificial_enabled && i<home->faction_count;i++) {
            TerritoryFaction *f=home->factions+i;
            if (!f->active) continue;
            if (home==world && (f->policies_enabled&QLCG_FACTION_POLICY_EXCLUSION)) state->enclosure_enabled=true;
            QlcgDollLifeCamp *camp=camp_mutable(home,f);
            float radius=32.f;
            if (camp && home==world && s->active) {
                for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
                    const QlcgDollLifeResident *r=camp->residents+j;
                    if (!r->placed) radius=fmaxf(radius,hypotf(r->x,r->z));
                }
            }
            bool standby=qlcg_doll_tier_camp_standby(view,home,f->wx,f->wz,radius);
            int camp_ring=qlcg_doll_tier_camp_ring(view,home,f->wx,f->wz,radius,standby);
            float dx=qlcg_camp_wrap_dx(world,f->wx-s->cam_x);
            bool nearby=standby || (home==world && hypotf(dx,f->wz-s->cam_z)<=s->mid_radius_m+radius);
            bool own=qlcg_doll_tier_owned(view,home,f);
            if (!camp && standby && (!s->atlas || s->atlas_detail)) {
                qlcg_civ_touch_faction(home,f);
                camp=qlcg_doll_roster(home,i,minute*60000.);
            }
            bool keep_materialized=own || (nearby && (!s->atlas || s->atlas_detail));
            if (!camp || !save_tier_camp(state,home,i,keep_materialized)) continue;
            if (camp->bucket_count && keep_materialized) {
                qlcg_doll_buckets_day(home,f,camp,view->day);
                qlcg_doll_buckets_expand(home,f,camp,minute);
            }
            LifeTime time=life_time(home,f,minute);
            bool ready=false;
            LifeLayout doors;
            uint32_t heir=qlcg_doll_heir(home,f,camp);
            bool diplomacy=view->host_flag && qlcg_polity_status(world,view->host,
                qlcg_polity_faction_ref(home,f))!=POLITY_NEUTRAL;
            for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
                QlcgDollLifeResident *r=camp->residents+j;
                if (!deep && !nearby && !r->placed && r->tier_ready && r->sim_tier>=DOLL_TIER_T6 &&
                    !r->combat.bleeding && !r->combat.quiet && !r->combat.unconscious) continue;
                if (standby && !s->atlas && r->indoor && !r->placed && !r->cave_mode && !r->controlled &&
                    r->tier_ready && r->sim_tier>=DOLL_TIER_T6 && time.clock>=360 && time.clock<1260 &&
                    (r->task!=DOLL_LIFE_REST || time.minute>=r->until_minute)) {
                    if (!ready) {
                        layout_for(home,f,&doors);
                        doors.nav=qlcg_camp_nav_sync(home,f,camp);
                        ready=true;
                    }
                    if (r->home_bound) qlcg_camp_resolve_home(doors.nav,camp,r);
                    exit_home(&doors,r);
                }
                int ring=r->placed?-1:camp_ring<0 && standby?DOLL_S3:camp_ring;
                QlcgDollTierCandidate e=qlcg_doll_tier_candidate(view,home,f,camp,r,heir,own,diplomacy,ring);
                if (!r->sim_ready) {r->last_sim_minute=camp->last_minute;r->sim_ready=true;}
                if (!save_tier_candidate(state,e)) break;
            }
        }
        for (QlcgDollLifeResident *r=home->independent;r;r=r->next_independent) {
            if (!r->sim_ready) {r->last_sim_minute=minute;r->sim_ready=true;}
            if (!save_tier_candidate(state,qlcg_doll_tier_candidate(view,home,NULL,NULL,r,0,false,false,-1))) break;
        }
    }
    qlcg_doll_tier_rank(state->candidates,state->candidate_count,state->real_seconds,s->atlas);
}

static TierLayout *tier_layout(struct QlcgDollLife *state,TierCamp *item,const TerritoryFaction *f,TierLayout *fallback) {
    TierLayout *entry=fallback;
    if (!item->layout_slot && state->layout_count==state->layout_capacity) {
        size_t capacity=state->layout_capacity?state->layout_capacity*2:4;
        TierLayout *layouts=realloc(state->layouts,capacity*sizeof(*layouts));
        if (layouts) {state->layouts=layouts;state->layout_capacity=capacity;}
    }
    bool existing=item->layout_slot!=0;
    if (!existing && state->layout_count<state->layout_capacity) item->layout_slot=++state->layout_count;
    if (item->layout_slot) entry=state->layouts+item->layout_slot-1;
    const MacroWorld *w=item->home;
    uint32_t farms=qlcg_civ_farms_revision(w);
    if (!existing || entry->land!=w->territory_revision || entry->work!=w->construction_revision ||
        entry->surface!=w->surface_revision || entry->farms!=farms) {
        layout_for(w,f,&entry->layout);
        entry->land=w->territory_revision;entry->work=w->construction_revision;
        entry->surface=w->surface_revision;entry->farms=farms;entry->nav_ready=false;
    }
    return entry;
}

static void tier_camp_actions(struct QlcgDollLife *state,TierCamp *item,TerritoryFaction *f,
        QlcgDollLifeCamp *camp,uint32_t mask,const QlcgDollTierView *view,int64_t minute,double deadline) {
    if (!mask) return;
    MacroWorld *w=item->home;
    const QlcgDollViewScope *scope=view->scope;
    LifeTime time=life_time(w,f,minute);
    bool occupation=false,ration=qlcg_civ_economy_ration(w,f,time.utc_day);
    uint32_t near=0,materialize=0,coarse=0,far=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (mask&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed) {leave_enclosure(r);leave_prayer(NULL,r);continue;}
        if (!qlcg_doll_tier_due(r,state->real_seconds,minute)) continue;
        if (r->sim_tier<=DOLL_TIER_T5 && scope->active && w==view->view_world) {
            near|=1u<<i;
            if (r->needs_placement) materialize|=1u<<i;
        } else {
            leave_enclosure(r);leave_prayer(NULL,r);
            far|=1u<<i;
            if (r->sim_tier<DOLL_TIER_T8) coarse|=1u<<i;
        }
    }
    TierLayout fallback,*entry=near||coarse?tier_layout(state,item,f,&fallback):NULL;
    LifeLayout *layout=entry?&entry->layout:NULL;
    if (near) {
        camp->tier=DOLL_LIFE_NEAR;
        bool sync=!entry->nav_ready || layout->nav!=camp->nav;
        if (sync) {
            layout->tiered=true;
            layout->movement=4.8f;
            layout->nav=qlcg_camp_nav_sync(w,f,camp);
            sync_chair(camp,layout);
            if (layout->nav) sync_nav_usage(w,f,camp,layout);
            entry->nav_ready=true;
        }
        if (layout->nav && materialize) {
            materialize_camp_residents(layout->nav,camp,time,materialize);
            for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (materialize&(1u<<i)) {
                QlcgDollLifeResident *r=camp->residents+i;
                if (!r->pending_visibility || r->indoor) continue;
                int hs=qlcg_camp_resolve_home(layout->nav,camp,r);
                if (hs>=0) {
                    const QlcgAffordance *door=layout->nav->slots+hs;
                    r->x=door->x;r->z=door->z;r->indoor=true;
                    r->door_blend=1;r->pending_visibility=false;
                } else for (int j=0;j<layout->nav->slot_count;j++) {
                    const QlcgAffordance *slot=layout->nav->slots+j;
                    float x=f->wx+slot->x,z=f->wz+slot->z;
                    float dx=qlcg_camp_wrap_dx(w,x-scope->cam_x);
                    if (hypotf(dx,z-scope->cam_z)>scope->view_radius_m ||
                        !qlcg_doll_in_frustum(scope,scope->cam_x+dx,z)) {
                        r->x=slot->x;r->z=slot->z;r->pending_visibility=false;break;
                    }
                }
            }
        }
        if (sync) guard_schedule(w,f,camp,time);
        if (!camp->cave_weather_ready || minute-camp->cave_weather_minute>=30) {
            camp->cave_storm=w->cave_geology && qlcg_doll_cave_weather(w,f->cx,f->cz,minute,NULL);
            camp->cave_weather_minute=minute;camp->cave_weather_ready=true;
        }
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (near&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            r->needs_placement=false;
            r->prayer.sampled=false;
            float enemy_x,enemy_z;
            if (r->battle_opponent.id && qlcg_doll_battle_goal(w,r,&enemy_x,&enemy_z)) {
                leave_enclosure(r);leave_prayer(layout,r);
                float x=qlcg_camp_wrap_dx(w,enemy_x-f->wx),z=enemy_z-f->wz;
                float distance=hypotf(x-r->x,z-r->z);
                if (distance>1.25f) walk_to(layout,r,x,z,atan2f(x-r->x,z-r->z));
                else {r->moving=false;r->routine_state=DOLL_STATE_GUARD;}
            } else if (r->following_player && view->view_world==w) {
                leave_enclosure(r);leave_prayer(layout,r);
                float dx=qlcg_camp_wrap_dx(w,scope->cam_x-f->wx),dz=scope->cam_z-f->wz;
                float x=dx-2.25f*sinf(scope->cam_yaw),z=dz-2.25f*cosf(scope->cam_yaw);
                walk_to(layout,r,x,z,scope->cam_yaw);
                if (view->host.id && qlcg_doll_contact_age(r,view->day)>0 && hypotf(r->x-x,r->z-z)<8)
                    qlcg_doll_record_contact(w,qlcg_doll_ref(w,f->id,r->id),minute*60000.,DOLL_CONTACT_FOLLOW);
            } else if (!enclosure_step(w,f,camp,layout,scope,r,time,ration)) {
                advance_resident(w,f,camp,layout,r,time,ration);
                if (!scope->atlas && scope->region)
                    qlcg_doll_social_step(w,w,f->id,r,state->wild_active.refs,state->wild_active.count,minute,deadline);
            }
            occupation=true;
        }
    }
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (coarse&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (sample_coarse_prayer(w,f,layout,r,time)) continue;
        r->prayer.sampled=false;
        if (r->task==DOLL_LIFE_RECOVER || r->role==DOLL_ROLE_PRIEST) continue;
        QlcgDollSample sample;
        if (sample_daily_routine(&layout->camp,r,r->role,time,r->id==camp->guard_owner,&sample)) {
            r->indoor=sample.indoor;r->moving=false;r->routine_state=(uint8_t)sample.state;r->routine_motion=sample.motion;
            r->x=r->sim_tier>=DOLL_TIER_T7?roundf(sample.x/CHUNK_SIZE)*CHUNK_SIZE:sample.x;
            r->z=r->sim_tier>=DOLL_TIER_T7?roundf(sample.z/CHUNK_SIZE)*CHUNK_SIZE:sample.z;
            r->yaw=sample.yaw;
            occupation=true;
        }
    }
    if (!item->crops_checked && camp->tier!=DOLL_LIFE_NEAR) {
        item->crops_checked=true;
        for (int i=0;i<QLCG_CIV_FARMS;i++) if (camp->crops[i].pending) deliver(w,f,camp,i);
    }
    if (far) distant_care(w,f,camp,time,fmax(1,minute-camp->last_minute),far&~qlcg_doll_away(camp),layout);
    if (occupation) camp->last_minute=minute;
}

static void tier_build_masks(struct QlcgDollLife *state,QlcgDollLifeStats *stats) {
    state->layout_count=0;
    for (size_t i=0;i<state->tier_camp_count;i++) {
        TierCamp *item=state->tier_camps+i;
        QlcgDollLifeCamp *camp=camp_mutable(item->home,item->home->factions+item->faction);
        memset(item->masks,0,sizeof(item->masks));
        item->movement=0;item->layout_slot=0;item->crops_checked=false;
        if (!camp) continue;
        bool near=false,middle=false,needs_nav=false;
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
            QlcgDollLifeResident *r=camp->residents+j;
            unsigned tier=r->tier_ready?r->sim_tier:DOLL_TIER_T8;
            item->masks[tier]|=1u<<j;
            stats->tiers[tier]++;
            near|=tier<=DOLL_TIER_T5;middle|=tier<=DOLL_TIER_T7;needs_nav|=tier<=DOLL_TIER_T6;
        }
        if (!needs_nav && camp->nav) {qlcg_camp_nav_free(camp->nav);camp->nav=NULL;}
        camp->tier=near?DOLL_LIFE_NEAR:middle?DOLL_LIFE_MID:DOLL_LIFE_DORMANT;
        stats->camps[camp->tier]++;
        for (unsigned j=0;j<camp->bucket_count;j++) stats->tiers[DOLL_TIER_T9]+=camp->buckets[j].count;
    }
}

static bool tier_work_due(const QlcgDollLifeResident *r,unsigned tier,double seconds,int64_t minute) {
    if (r->durability<=0 || (r->battle_opponent.id && r->battle_next_minute<=minute) ||
        qlcg_doll_tier_minute_due(r,minute) || (!r->placed && !r->controlled &&
        qlcg_doll_tier_moves_continuously(r) && (r->moving || r->door_blend>0))) return true;
    if (r->placed || r->controlled) return false;
    return tier<DOLL_TIER_T6?r->decision_at<=seconds:r->decision_at<=minute ||
        r->decision_at>minute+qlcg_doll_tier_cadence[tier].minutes;
}

static void tier_run_band(struct QlcgDollLife *state,const QlcgDollTierView *view,
        int first,int last,int64_t minute,double deadline,QlcgDollLifeStats *stats) {
    size_t count=state->tier_camp_count;
    for (int tier=first;tier<=last && count;tier++) {
        size_t start=state->tier_cursor[tier]%count;
        for (size_t index=0;index<count;index++) {
            size_t at=(start+index)%count;
            TierCamp *item=state->tier_camps+at;
            uint32_t mask=tier<DOLL_TIER_T9?item->masks[tier]:0;
            if (!mask && tier!=DOLL_TIER_T9) continue;
            MacroWorld *home=item->home;
            TerritoryFaction *f=home->factions+item->faction;
            QlcgDollLifeCamp *camp=camp_mutable(home,f);
            if (!camp || (tier==DOLL_TIER_T9 && (!camp->bucket_count || camp->bucket_day>=view->day))) continue;
            if (home->life_clock_ready && home->life_minute<minute) continue;
            uint32_t bodies=0,work=0;
            for (int i=0;i<QLCG_LIFE_RESIDENTS && mask;i++) if (mask&(1u<<i)) {
                uint32_t bit=1u<<i;
                mask&=~bit;
                QlcgDollLifeResident *r=camp->residents+i;
                if (!(camp->active_slots&bit) || !tier_work_due(r,(unsigned)tier,state->real_seconds,minute)) continue;
                work|=bit;
                if (r->durability<=0 || r->battle_opponent.id || qlcg_doll_tier_minute_due(r,minute)) bodies|=bit;
            }
            if (!work && tier!=DOLL_TIER_T9) continue;
            if (tier>DOLL_TIER_T2 && qlcg_now_ms()>=deadline) {
                stats->deferred++;stats->deferred_tiers[tier]++;
                state->tier_cursor[tier]=(unsigned)at;
                break;
            }
            if (tier==DOLL_TIER_T9) qlcg_doll_buckets_day(home,f,camp,view->day);
            else {
                for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (work&(1u<<i)) {
                    QlcgDollLifeResident *r=camp->residents+i;
                    if (r->battle_opponent.id) tier_encounter((MacroWorld *)view->view_world,qlcg_doll_ref(home,f->id,r->id),r,minute);
                }
                if (bodies) tier_age_camp(home,f,camp,bodies,minute,view->scope->active && home==view->view_world);
                if (camp_mutable(home,f)!=camp) continue;
                work&=camp->active_slots;
                tier_camp_actions(state,item,f,camp,work,view,minute,deadline);
                if (home==view->view_world && view->scope->active && tier<=DOLL_TIER_T4)
                    item->movement|=work;
                if (tier==DOLL_TIER_T8 && !item->keep_materialized) {
                    uint32_t heir=qlcg_doll_heir(home,f,camp);
                    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((work&camp->active_slots)&(1u<<i)) {
                        QlcgDollLifeResident *r=camp->residents+i;
                        if (r->space_ring==DOLL_S5 && r->last_sim_minute==minute)
                            qlcg_doll_bucket_add(home,f,camp,r,view->day,heir);
                    }
                }
            }
            state->tier_cursor[tier]=(unsigned)(at+1);
        }
    }
}

static void update_tiers(MacroWorld *w,double unix_ms,double dt,int cx,int cz,const QlcgDollViewScope *scope) {
    static const double budgets[]={1.2,.6,.4,.3};
    static const int ends[]={DOLL_TIER_T2,DOLL_TIER_T5,DOLL_TIER_T7,DOLL_TIER_T9};
    double started=qlcg_now_ms();
    int64_t minute;
    if (!clock_minute(unix_ms,&minute)) return;
    qlcg_doll_life_prepare_frame(w);
    qlcg_doll_life_calendar(w,unix_ms);
    struct QlcgDollLife *state=life_state(w);
    if (!state) return;
    float motion=isfinite(dt) && dt>0?(float)fmin(1.,dt):0;
    state->real_seconds+=motion;
    QlcgDollTierView view=qlcg_doll_tier_view(w,scope,minute);
    uint64_t revision=tier_input_revision(&view);
    const QlcgDollViewScope *prior=&state->previous_scope;
    int64_t hour=(minute-minute_of_day(minute)%60)/60;
    bool view_changed=scope->view_revision!=prior->view_revision;
    bool deep=!state->tick || state->classified_hour!=hour || state->tier_revision!=revision ||
        scope->atlas!=prior->atlas || scope->atlas_detail!=prior->atlas_detail || scope->active!=prior->active ||
        (!scope->atlas && view_changed) ||
        !same_target(scope->interaction,prior->interaction) || !same_target(scope->combat_target,prior->combat_target);
    bool changed=scope->region!=prior->region || fabsf(scope->cam_x-prior->cam_x)>=1 ||
        fabsf(scope->cam_z-prior->cam_z)>=1 || fabsf(scope->cam_yaw-prior->cam_yaw)>=.017f ||
        !same_target(scope->aim,prior->aim) || scope->view_radius_m!=prior->view_radius_m;
    if (deep || changed || state->real_seconds>=state->classify_at) {
        classify_tier_camps(w,&view,state,minute,deep || view_changed);
        state->classify_at=state->real_seconds+.25;
        state->tier_revision=revision;state->classified_hour=hour;
        state->previous_scope=*scope;
        state->tick++;
    }
    find_enclosures(w,scope,state,fmin(started+life_budget_ms,qlcg_now_ms()+.25));

    Inventory *bag=view.host_world?view.host_world->active_host_inventory:NULL;
    QlcgDollLifeResident *host=bag?qlcg_doll_resolve(w,view.host,NULL,NULL):NULL;
    if (host && host->controlled) host->inventory=*bag;
    else bag=NULL;
    QlcgDollLifeStats stats={0};
    tier_build_masks(state,&stats);
    size_t planes=w->planes?w->planes->count:1;
    for (int i=0;i<4;i++) {
        double at=qlcg_now_ms(),deadline=fmin(started+life_budget_ms,at+budgets[i]);
        int first=i?ends[i-1]+1:DOLL_TIER_T0;
        bool camp_first=(state->tier_revision+state->tick+(unsigned)floor(state->real_seconds*60))%2==0;
        if (camp_first) tier_run_band(state,&view,first,ends[i],minute,deadline,&stats);
        for (size_t p=0;p<planes;p++) {
            MacroWorld *home=w->planes?w->planes->items[p]:w;
            if (home->life_clock_ready && home->independent)
                tier_age_independents(home,home->life_minute,i,first,ends[i],deadline,&stats);
        }
        if (!camp_first) tier_run_band(state,&view,first,ends[i],minute,deadline,&stats);
        if (i==1 && scope->active && motion>0) for (size_t j=0;j<state->tier_camp_count;j++) {
            TierCamp *item=state->tier_camps+j;
            if (!item->movement) continue;
            TerritoryFaction *f=item->home->factions+item->faction;
            step_t0_camp(item->home,f,camp_mutable(item->home,f),scope,motion,item->movement);
        }
        stats.budget_ms[i]=qlcg_now_ms()-at;
    }
    QlcgWildView wild=qlcg_wild_view(w,scope,cx,cz);
    wild.seconds=state->real_seconds;wild.deadline=started+life_budget_ms;wild.stats=&stats;
    update_wild_worlds(w,&wild,&state->wild_active);
    qlcg_wild_step_visible(&wild,&state->wild_active,motion);
    if (bag) {
        host=qlcg_doll_resolve(w,view.host,NULL,NULL);
        if (host && host->controlled) *bag=host->inventory;
        else if (!host) inventory_reset(bag);
    }
    stats.update_ms=qlcg_now_ms()-started;
    stats.over_budget=stats.update_ms>life_budget_ms;
    state->stats=stats;
}

void qlcg_doll_life_update_view(MacroWorld *w,double unix_ms,double real_dt,
                                int player_cx,int player_cz,const QlcgDollViewScope *scope) {
    int64_t minute;
    if (!w || !clock_minute(unix_ms,&minute)) return;
    if ((scope && scope->tiered) || w->doll_tiered) {
        QlcgDollViewScope fallback=scope?*scope:(QlcgDollViewScope){
            .cam_x=(player_cx+.5f)*CHUNK_SIZE,.cam_z=(player_cz+.5f)*CHUNK_SIZE,
            .view_radius_m=256,.standby_radius_m=416,.mid_radius_m=928,.active=true};
        fallback.tiered=true;
        update_tiers(w,unix_ms,real_dt,player_cx,player_cz,&fallback);
        return;
    }
    qlcg_doll_life_clock(w,unix_ms);
    if ((!w->opt.artificial_enabled || w->faction_count<=0) && !w->independent && !w->placed_used && !w->planes) return;
    struct QlcgDollLife *state=life_state(w);
    if (!state) return;
    if (isfinite(real_dt) && real_dt>0) state->elapsed+=fmin(1.0,real_dt);
    int count=qlcg_clampi(w->faction_count,0,MAX_FACTIONS);
    QlcgWildView view=qlcg_wild_view(w,scope,player_cx,player_cz);
    bool visible=view.scope!=NULL;
    bool view_changed=state->view_ready!=visible || (visible &&
        (fabsf(scope->view_radius_m-state->view_radius)>32.f ||
         fabsf(qlcg_camp_wrap_dx(w,view.x-state->view_x))>64.f || fabsf(view.z-state->view_z)>64.f));
    if (state->tick && state->elapsed<1.0 && !view_changed) {
        if (visible && isfinite(real_dt) && real_dt>0) {
            double started=qlcg_now_ms();
            for (int i=0;i<count && w->opt.artificial_enabled;i++) {
                const TerritoryFaction *f=w->factions+i;
                QlcgDollLifeCamp *camp=f->active?camp_mutable(w,f):NULL;
                if (camp && camp->tier==DOLL_LIFE_NEAR) {
                    classify_camp_residents(w,f,camp,DOLL_LIFE_NEAR,scope);
                    step_t0_camp(w,f,camp,scope,(float)real_dt,camp->active_slots);
                }
            }
            qlcg_wild_step_visible(&view,&state->wild_active,(float)real_dt);
            state->stats.update_ms=qlcg_now_ms()-started;
        }
        return;
    }
    state->elapsed=fmod(state->elapsed,1.0);
    state->tick++;
    state->view_ready=visible;state->view_x=view.x;state->view_z=view.z;
    if (visible) state->view_radius=scope->view_radius_m;
    double started=qlcg_now_ms(),total_deadline=started+life_budget_ms;
    QlcgDollLifeStats stats={0};
    int tiers[MAX_FACTIONS]={0};
    if (w->opt.artificial_enabled && count>0) {
        if (scope && scope->active) {
            float standby_r=fmaxf(scope->view_radius_m+160.f,scope->standby_radius_m);
            float mid_r=fmaxf(standby_r+512.f,scope->mid_radius_m);
            for (int i=0;i<count;i++) {
                const TerritoryFaction *f=w->factions+i;
                tiers[i]=-1;
                if (!f->active || f->id!=i) continue;
                float dx=qlcg_camp_wrap_dx(w,f->wx-scope->cam_x),dz=f->wz-scope->cam_z;
                float d=hypotf(dx,dz);
                if (d<=standby_r+48.f) {
                    tiers[i]=DOLL_LIFE_NEAR;
                    qlcg_civ_touch_faction(w,w->factions+i);
                } else if (d<=mid_r || qlcg_civ_faction_attention(w,f,player_cx,player_cz,true)==CIV_ATTN_CONCERNED) {
                    tiers[i]=DOLL_LIFE_MID;
                } else {
                    tiers[i]=DOLL_LIFE_DORMANT;
                }
            }
        } else {
            int closest[LIFE_NEAR_CAMPS]={-1,-1,-1,-1};
            double distances[LIFE_NEAR_CAMPS]={INFINITY,INFINITY,INFINITY,INFINITY};
            for (int i=0;i<count;i++) {
                const TerritoryFaction *f=w->factions+i;
                tiers[i]=-1;
                if (!f->active || f->id!=i) continue;
                double distance=faction_distance_sq(w,f,player_cx,player_cz);
                tiers[i]=distance<=LIFE_MID_METERS*LIFE_MID_METERS?DOLL_LIFE_MID:DOLL_LIFE_DORMANT;
                if (distance>LIFE_NEAR_METERS*LIFE_NEAR_METERS) continue;
                for (int j=0;j<LIFE_NEAR_CAMPS;j++) if (distance<distances[j]) {
                    for (int k=LIFE_NEAR_CAMPS-1;k>j;k--) {distances[k]=distances[k-1];closest[k]=closest[k-1];}
                    distances[j]=distance;closest[j]=i;
                    break;
                }
            }
            for (int i=0;i<LIFE_NEAR_CAMPS && closest[i]>=0;i++) {
                tiers[closest[i]]=DOLL_LIFE_NEAR;
                qlcg_civ_touch_faction(w,w->factions+closest[i]);
            }
        }
        for (int i=0;i<count;i++) if (tiers[i]>=0) stats.camps[tiers[i]]++;
        for (int tier=DOLL_LIFE_NEAR;tier<=DOLL_LIFE_DORMANT;tier++) {
            double deadline=fmin(total_deadline,qlcg_now_ms()+tier_budget_ms[tier]);
            unsigned start=state->cursor[tier]%count;
            for (int step=0;step<count;step++) {
                unsigned id=(start+(unsigned)step)%count;
                if (tiers[id]!=tier) continue;
                TerritoryFaction *f=w->factions+id;
                QlcgDollLifeCamp *camp=camp_mutable(w,f);
                if (tier==DOLL_LIFE_DORMANT && (!camp || (camp->tier==tier && minute-camp->last_minute<LIFE_FAR_MINUTES))) continue;
                if (tier==DOLL_LIFE_MID && camp && camp->tier==tier && minute-camp->last_minute<LIFE_MID_MINUTES) continue;
                if (qlcg_now_ms()>=deadline) {stats.deferred++;continue;}
                step_camp(w,f,camp,tier,life_time(w,f,minute),unix_ms,scope);
                state->cursor[tier]=id+1u;
            }
        }
        if (scope && scope->active && isfinite(real_dt) && real_dt>0) {
            for (int i=0;i<count;i++) if (tiers[i]==DOLL_LIFE_NEAR) {
                const TerritoryFaction *f=w->factions+i;
                QlcgDollLifeCamp *camp=camp_mutable(w,f);
                if (camp) step_t0_camp(w,f,camp,scope,(float)real_dt,camp->active_slots);
            }
        }
    }
    update_wild_worlds(w,&view,&state->wild_active);
    qlcg_wild_step_visible(&view,&state->wild_active,(float)real_dt);
    stats.update_ms=qlcg_now_ms()-started;
    state->stats=stats;
}
void qlcg_doll_life_update(MacroWorld *w,double unix_ms,double real_dt,int player_cx,int player_cz) {
    qlcg_doll_life_update_view(w,unix_ms,real_dt,player_cx,player_cz,NULL);
}
void qlcg_doll_life_jump(MacroWorld *w,double unix_ms) {
    int64_t minute;
    qlcg_doll_life_clock(w,unix_ms);
    if (!w || !w->doll_life || !clock_minute(unix_ms,&minute)) return;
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
    return f && w->lots && local_position(w,f,r,&x,&z) && qlcg_lot_on_altar(w,f,x,z);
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
    int span=(amount*NEED_RATE_UNIT-need_phase(minute,rate)+rate-1)/rate;
    return span<step?span:step;
}

static int64_t needs_span(const QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,int64_t minute,
                          int64_t step,NeedRates rate,LifeNeeds needs,bool has_food,bool auto_food) {
    if (r->satiety)
        step=limit_need_step(minute,step,rate.satiety,r->satiety>300?r->satiety-300:1);
    if (r->physiology_rest) step=limit_need_step(minute,step,rate.recovery,p->base.wake_threshold-r->energy);
    else if (!needs.rest) step=limit_need_step(minute,step,rate.energy,r->energy-p->base.rest_threshold);
    int threshold=auto_food?p->base.meal_threshold:has_food?350:-1;
    if (needs.ration && !needs.visible_meals && r->meal_day!=needs.time.day && threshold<300) threshold=300;
    if (threshold>=0) {
        if (r->satiety<=threshold) return 1;
        step=limit_need_step(minute,step,rate.satiety,r->satiety-threshold);
    }
    int64_t phase=minute%15;
    if (phase<0) phase+=15;
    if (step>15-phase) step=15-phase;
    if (r->social) {
        bool variable_wear=r->social<=300 || (r->will==QLCG_LIFE_NEED_MAX && r->social>=700);
        step=limit_need_step(minute,step,rate.social,variable_wear?1:r->social-300);
    }
    return step;
}

static void coarse_meal(QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,LifeNeeds needs) {
    if (needs.visible_meals || r->combat.unconscious || r->physiology_rest ||
        r->following_player || r->battle_opponent.id) return;
    if (r->task==DOLL_LIFE_MEAL && r->self_meal) {
        if (needs.time.minute<r->until_minute) return;
        if (!needs.rest && r->target==DOLL_LIFE_HOME && !r->placed && assigned_home(r)) eat_home_meal(r,r->self_meal);
        routine(r);
    }
    if (needs.rest) return;
    int clock=needs.time.clock;
    if (clock==LUNCH_START+45 || clock==DINNER_START+25) {
        if (ration_due(r,p,needs.time,needs.ration)) serve_ration(needs.camp,r,needs.time.day);
        else coarse_self_meal(needs.camp,r,p,needs.time,needs.ration);
    } else if (clock==breakfast_start(p) || clock==snack_start(qlcg_doll_personality_bed(p,false),false)) {
        coarse_self_meal(needs.camp,r,p,needs.time,needs.ration);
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
    NeedRates rates={need_rate(p->base.satiety_decay*decay*(wild && !activity?1./3:1)),
        need_rate(p->base.energy_decay*decay),need_rate(4*p->base.sleep_recovery),
        need_rate(p->base.social_decay*decay/(wild?3.:4.))};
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
        int clock=wild?minute_of_day(local):0;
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
            int goal=qlcg_clampi(qlcg_doll_will_target(r)-shock,0,QLCG_LIFE_NEED_MAX);
            bool moves=(r->will<goal && goal>=720 && !qlcg_doll_in_danger(r)) ||
                (r->will>goal && (shock || will_under_stress(r))) || r->will_shock || r->combat.bleeding;
            if (moves) {
                int64_t phase=minute%15;
                if (phase<0) phase+=15;
                int64_t next=15-phase;
                if (next<step) step=next;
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
            r->will=add_need(r->will,2);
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
            r->satiety=add_need(r->satiety,-need_delta(minute,step,rates.satiety));
            r->energy=add_need(r->energy,need_delta(minute,step,resting?rates.recovery:-rates.energy));
            r->social=add_need(r->social,-need_delta(minute,step,rates.social));
            if (has_food && (r->satiety<=350 || (auto_food && r->satiety<=p->base.meal_threshold))) {
                if (auto_food && !qlcg_doll_auto_eat(NULL,r,true)) auto_food=false;
                while (r->satiety<=350 && qlcg_doll_auto_eat(NULL,r,false)) {}
                has_food=inventory_has_items(&r->inventory);
            }
            int meal_clock=needs.time.clock+(int)(minute+step-1-from);
            if (needs.ration && !needs.visible_meals && !r->combat.unconscious &&
                r->satiety<=300 && r->meal_day!=needs.time.day && meal_clock>=360 && meal_clock<1260)
                serve_ration(needs.camp,r,needs.time.day);
        }
        if (r->controlled && step==1) {
            bool social_tick=elapsed_ticks(minute,1,3)!=0;
            if (activity || social_tick) r->satiety=add_need(r->satiety,-1);
            if (keep_eating && r->satiety<=625 && !qlcg_doll_auto_eat(NULL,r,true)) keep_eating=false;
            r->energy=add_need(r->energy,activity?-1:4);
            if (social_tick) r->social=add_need(r->social,company?1:-1);
        }
        if (wild && step==1) {
            bool waking=!wild_night && !r->physiology_rest && !temperature.sheltered;
            if (r->task==DOLL_LIFE_MEAL && r->self_meal && minute>=r->until_minute) routine(r);
            if (waking && keep_eating && !r->combat.unconscious) {
                LifeTime time={.minute=minute,.clock=clock,.day=qlcg_doll_game_day(local)};
                uint8_t slot=r->following_player || r->battle_opponent.id?0:claim_self_meal(r,p,time,false,true);
                if (slot && eat_carried_meal(r,slot)) {
                    start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,DOLL_LIFE_NO_TARGET,minute+self_meal_duration(p,slot));
                    r->moving=r->active_motion=false;r->wild_mode=DOLL_WILD_NONE;r->self_meal=slot;
                }
                if (r->satiety<=p->base.meal_threshold && !qlcg_doll_auto_eat(NULL,r,true) &&
                    r->satiety<=qlcg_clampi(p->base.meal_threshold-205,220,600))
                    keep_eating=qlcg_doll_auto_eat(NULL,r,false);
            }
            r->satiety=add_need(r->satiety,-need_delta(minute,1,rates.satiety));
            r->energy=add_need(r->energy,need_delta(minute,1,waking && activity?-rates.energy:rates.recovery));
            r->social=add_need(r->social,-need_delta(minute,1,rates.social));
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
typedef struct { const MacroWorld *world; int cell; int32_t day; float value; } LifeTemperature;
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
        if (f) result.outside=place!=home || !owns_position(home,f,x,z);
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

static QlcgDollLifeResident *choose_heir(const MacroWorld *w,QlcgDollLifeCamp *camp,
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
    QlcgDollLifeResident *leader=resident_at(c,f->leader_id);
    if (!leader) return 0;
    const QlcgDollLifeResident *heir=choose_heir(w,c,qlcg_doll_family_ref(w,leader),leader->id,NULL);
    return heir?heir->id:0;
}

static void elect_leader(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeResident *best) {
    if (!qlcg_doll_named(best) && best->age_days>0) {
        const char *name=qlcg_culture_pick_name(w,f,best->id,false);
        snprintf(best->name,sizeof(best->name),"%s",name?name:tr("doll.resident"));
    }
    f->leader_id=best->id;
    snprintf(f->leader_name,sizeof(f->leader_name),"%s",best->name);
    qlcg_doll_family_sync(w,best);
}

/* 同刻损坏先结算，再选首领。 */
static void age_camp_span(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,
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
        QlcgDollLifeResident *leader=resident_at(camp,f->leader_id);
        QlcgDollFamilyRef parent=leader?qlcg_doll_family_ref(w,leader):(QlcgDollFamilyRef){0};
        uint32_t broken=0;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&(1u<<i)) && loss[i]>=0 && loss[i]<=event+1e-10) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (r->controlled && w->opt.play_mode==PLAY_MODE_SURVIVAL) f->rebuilding_host=true;
            int job=qlcg_doll_job(r->role);
            if (job>=0 && f->occupations[job]) f->occupations[job]--;
            int64_t death_minute=from+(int64_t)ceil(event*LIFE_DAY_MINUTES);
            if (w->doll_tiered && r->sim_ready && r->last_sim_minute<death_minute) death_minute=r->last_sim_minute;
            qlcg_chronicle_death(w,f,r,death_minute);
            qlcg_armies_remove_members(w,f->id,1u<<i);
            retire_resident(w,f,camp,i);
            camp->active_slots&=~(1u<<i);
            broken|=1u<<i;
        }
        qlcg_caravan_remove(w,camp,broken,true);
        qlcg_doll_repair_links(camp);camp->revision++;
        qlcg_civ_population_changed(w,f);
        bool expanded=false;
        if (!camp->active_slots && camp->bucket_count) {
            qlcg_doll_buckets_expand(w,f,camp,from+(int64_t)ceil(event*LIFE_DAY_MINUTES));
            expanded=camp->active_slots!=0;
        }
        if (!camp->active_slots && f->additional_residents) {
            for (int i=0;i<QLCG_LIFE_RESIDENTS && f->additional_residents;i++) if (!(camp->reclaim_slots&(1u<<i))) {
                if (!move_town_resident(w,f,camp,f->additional_residents-1,i,(from+elapsed)*60000.)) break;
                loss[i]=-1;
            }
            if (camp->active_slots) {
                for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {elect_leader(w,f,camp->residents+i);break;}
                w->territory_revision++;
                return;
            }
        }
        if (!camp->active_slots) {
            if (!camp->bucket_count && !f->additional_residents && !camp->reclaim_slots &&
                qlcg_lot_abandon(w,f,start+event,(from+event*LIFE_DAY_MINUTES)*60000.0)) {
                qlcg_camp_nav_free(camp->nav);
                free(camp);w->doll_life->camp[f->id]=NULL;
            } else {
                f->leader_id=0;f->leader_name[0]=0;
                w->territory_revision++;
            }
            return;
        }
        if (!expanded && resident_at(camp,f->leader_id)) continue;
        double remaining[QLCG_LIFE_RESIDENTS]={0};
        double minutes=event*LIFE_DAY_MINUTES;
        int64_t whole=(int64_t)floor(minutes);
        uint32_t local=camp->active_slots&~qlcg_doll_away(camp);
        if (!local) qlcg_caravan_recall(w,camp);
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
        QlcgDollLifeResident *best=choose_heir(w,camp,parent,0,remaining);
        if (best) {elect_leader(w,f,best);w->territory_revision++;}
        if (expanded) return;
    }
}

static void remove_independent(MacroWorld *w,QlcgDollLifeResident **link,int64_t minute) {
    QlcgDollLifeResident *r=*link;
    qlcg_chronicle_death(w,NULL,r,minute);
    qlcg_army_end_exile(w,r->id);
    qlcg_doll_unplace(w,NULL,r);
    *link=r->next_independent;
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
    if (r->durability<=0) qlcg_chronicle_death(home,f,r,minute);
    return damage;
}

int qlcg_doll_strike_from(MacroWorld *world,QlcgDollRef actor_ref,QlcgDollRef target,QlcgDollHitPart part,
                          InventoryItem weapon,int power,uint32_t roll,double unix_ms) {
    int64_t minute;
    if (!world || !clock_minute(unix_ms,&minute)) return 0;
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
        age_camp_span(home,f,camp_mutable(home,f),home->life_minute,0,home->life_days,true);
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
        local=make_camp_body(w,f,camp,slot);
        child=&local;
    } else {
        child=make_independent(w);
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
        if (!lost && !index_resident(w,housed?f:NULL,child,true)) {if (!housed) free(child);return false;}
    } else {
        child->plane_x=w->opt.plane_x;child->plane_z=w->opt.plane_z;
    }
    if (!qlcg_doll_family_birth(w,housed?f->id:-1,child,f?f->id:-1,mother)) {
        if (child->placed && !lost) index_resident(w,housed?f:NULL,child,false);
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
    } else if (!lost) add_independent(independents,child);
    else free(child);
    mother->clan=clan;
    qlcg_doll_family_sync(w,mother);
    return true;
}

static void age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,double start) {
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
        age_camp_span(w,f,camp,from,step,start,combat_loss || shortest<=step*wear_limit+1e-9);
        if (!camp_mutable(w,f)) return;
        from+=step;elapsed-=step;start+=step/(double)LIFE_DAY_MINUTES;
        for (int i=0;pregnancies && i<QLCG_LIFE_RESIDENTS;i++) if (pregnancies&camp->active_slots&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (r->gestation_minutes<0 && newborn(w,f,camp,r,from,elapsed,&w->independent))
                finish_gestation(r);
        }
    }
}

void qlcg_doll_set_event_rules(MacroWorld *w,const QlcgDollEventRules *rules) {
    struct QlcgDollLife *state=w?life_state(w):NULL;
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
        int personal[]={qlcg_doll_personality_wake(p),bed,breakfast_start(p),LUNCH_START+45,DINNER_START+25,
                        snack_start(bed,false)};
        for (unsigned i=0;i<sizeof(personal)/sizeof(*personal);i++)
            if (time.clock<personal[i] && personal[i]<next) next=personal[i];
    }
    return time.minute+next-time.clock;
}

static bool tier_advance_person(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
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
    int32_t meal_day=stage_meal?life_time(w,f,to).day:INT32_MIN;
    DollQuality quality=(DollQuality)w->opt.doll_quality;
    LifeEventWindow events={.r=r,.rules=w->doll_life?&w->doll_life->events:NULL};
    bool altar=!r->prayer.sampled && at_friendly_altar(w,f,r);
    while (r->last_sim_minute<to) {
        int64_t from=r->last_sim_minute;
        LifeTime time=f?life_time(w,f,from):(LifeTime){.minute=from,.clock=minute_of_day(from)};
        int64_t end=next_local_boundary(time,p,managed);
        int hour=time.clock/60;
        if (r->sim_tier<=DOLL_TIER_T5 && end-from>60-time.clock%60) end=from+60-time.clock%60;
        int64_t midnight=from+1440-minute_of_day(from);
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
            float day_night=r->sim_tier<=DOLL_TIER_T5?
                3.0f*cosf(QLCG_TAU*(hour+.5f-14.f)/24.f):
                time.clock>=360 && time.clock<1080?1.55f:-1.55f;
            ambient.ambient+=day_night;
        }
        int64_t ticks=end-from;
        bool ration=managed && qlcg_civ_economy_ration(w,f,time.utc_day);
        bool rest=managed && (time.clock<qlcg_doll_personality_wake(p) || time.clock>=qlcg_doll_personality_bed(p,false));
        LifeNeeds needs={.managed=managed,.rest=rest,.ration=ration,.visible_meals=stage_meal && time.day==meal_day,
                         .camp=camp,.time=time};
        double loss=advance_body_segment(r,from,ticks,ambient,travelling,altar,quality,needs);
        r->last_sim_minute=end;
        if (loss>=0) {
            r->last_sim_minute=from+(int64_t)ceil(loss*LIFE_DAY_MINUTES);
            return false;
        }
        life_events(&events,end-1,end,apply_life_event);
        if (r->durability<=0) return false;
        if (r->gestation_minutes<0 && newborn(w,f,camp,r,end,0,arrivals)) finish_gestation(r);
    }
    return true;
}

static const MacroWorld *encounter_position(const MacroWorld *home,int faction,const QlcgDollLifeResident *r,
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
    return peer && peer->durability>0 && encounter_position(home,faction,peer,x,z)==w;
}

bool qlcg_doll_battle_begin(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,double unix_ms) {
    int64_t minute;
    if (qlcg_doll_ref_equal(&a,&b) || !clock_minute(unix_ms,&minute)) return false;
    MacroWorld *home[2];
    int faction[2];
    QlcgDollLifeResident *first=qlcg_doll_resolve(w,a,home,faction);
    QlcgDollLifeResident *second=qlcg_doll_resolve(w,b,home+1,faction+1);
    if (!first || !second || first->durability<=0 || second->durability<=0 ||
        first->battle_opponent.id || second->battle_opponent.id) return false;
    float x,z,xx,zz;
    const MacroWorld *place=encounter_position(home[0],faction[0],first,&x,&z);
    if (!place || encounter_position(home[1],faction[1],second,&xx,&zz)!=place ||
        hypotf(qlcg_camp_wrap_dx(place,x-xx),z-zz)>128.f) return false;
    qlcg_doll_life_prepare_frame(w);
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

static void tier_encounter(MacroWorld *root,QlcgDollRef ref,QlcgDollLifeResident *r,int64_t minute) {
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
    const MacroWorld *place=encounter_position(home,faction,r,&x,&z);
    if (!place || encounter_position(other,other_faction,peer,&xx,&zz)!=place) return;
    float distance=hypotf(qlcg_camp_wrap_dx(place,x-xx),z-zz);
    if (distance>160.f) {
        r->battle_opponent=peer->battle_opponent=(QlcgDollRef){0};
        return;
    }
    bool on_screen=r->tier_ready && peer->tier_ready &&
        r->movement_tier<=DOLL_TIER_T2 && peer->movement_tier<=DOLL_TIER_T2;
    if ((r->controlled || peer->controlled) && !on_screen) return;
    QlcgDollLifeCamp *camp=camp_mutable(home,faction>=0?home->factions+faction:NULL);
    QlcgDollLifeCamp *peer_camp=camp_mutable(other,other_faction>=0?other->factions+other_faction:NULL);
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
        if (!tier_advance_person(home,f,camp,r,event,&home->independent,&temperature,false) ||
            !tier_advance_person(other,g,peer_camp,peer,event,&other->independent,&temperature,false)) break;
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
    if (resident && resident->battle_opponent.id) tier_encounter(w,fighter,resident,minute);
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

static bool distant_tea_body(const QlcgDollLifeResident *r) {
    return r && r->sim_ready && r->tier_ready && r->sim_tier>=DOLL_TIER_T6 &&
        !r->controlled && !r->placed && r->durability>0;
}

static uint32_t tier_tea_boundary(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                  uint32_t mask,int64_t *end) {
    uint32_t scheduled=0;
    uint32_t eligible=camp->active_slots&~qlcg_doll_away(camp);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (eligible&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->partner_id || r->id>=r->partner_id || !distant_tea_body(r)) continue;
        QlcgDollLifeResident *mate=resident_at(camp,r->partner_id);
        if (!distant_tea_body(mate) || mate->partner_id!=r->id) continue;
        uint32_t pair=(1u<<i)|(1u<<mate->slot);
        if (!(pair&mask) || (pair&eligible)!=pair) continue;
        int64_t after=r->last_sim_minute>mate->last_sim_minute?r->last_sim_minute:mate->last_sim_minute;
        if (after>=*end) continue;
        LifeTime time=life_time(w,f,after);
        int64_t tea=after+840-time.clock+(time.clock>=840?LIFE_DAY_MINUTES:0);
        if (tea>*end) continue;
        if (tea<*end) {scheduled=0;*end=tea;}
        scheduled|=pair;
    }
    return scheduled;
}

static void tier_finish_tea(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,uint32_t scheduled,LifeTime time) {
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((scheduled&camp->active_slots)&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!r->partner_id || r->id>=r->partner_id || r->id==camp->guard_owner || !tea_possible(r,time)) continue;
        QlcgDollLifeResident *mate=resident_at(camp,r->partner_id);
        if (!tea_possible(mate,time) || !(scheduled&(1u<<mate->slot)) || mate->id==camp->guard_owner ||
            r->last_sim_minute!=time.minute || mate->last_sim_minute!=time.minute ||
            (r->social>qlcg_doll_resident_profile(r)->base.tea_threshold &&
             mate->social>qlcg_doll_resident_profile(mate)->base.tea_threshold)) continue;
        finish_tea(w,camp,f,r,mate,time);
    }
}

static void tier_age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,uint32_t mask,int64_t minute,
                         bool visible_meals) {
    LifeTemperature temperature={0};
    DollQuality quality=(DollQuality)w->opt.doll_quality;
    bool prayer=w->lots && (qlcg_faction_policy_effective(w,f)&QLCG_FACTION_POLICY_PRAYER);
    bool altar_checked=false,has_altar=false;
    for (;;) {
        int64_t lifecycle=tier_lifecycle_boundary(camp,quality,minute),end=lifecycle;
        uint32_t scheduled=tier_tea_boundary(w,f,camp,mask,&end);
        uint32_t current=end==lifecycle && lifecycle<minute?camp->active_slots:(mask|scheduled)&camp->active_slots;
        bool broken=false;
        LifeTime time=prayer?life_time(w,f,end):(LifeTime){0};
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (current&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            int64_t before=r->sim_ready?r->last_sim_minute:end;
            if (!tier_advance_person(w,f,camp,r,end,&w->independent,&temperature,visible_meals)) {
                broken=true;
                continue;
            }
            if (prayer && end>before && coarse_prayer_body(w,f,r)) {
                int finish=prayer_batch_start(r)+PRAYER_MINUTES;
                int crossed=(time.clock-finish+LIFE_DAY_MINUTES)%LIFE_DAY_MINUTES;
                int32_t prayer_day=time.day-(time.clock<finish);
                if (end-crossed<=before || (r->prayer.completed && r->prayer.day==prayer_day)) continue;
                if (!altar_checked) {
                    float x,z;
                    has_altar=qlcg_lot_altar(w,f,&x,&z);
                    altar_checked=true;
                }
                if (has_altar) finish_prayer(r,prayer_day);
            }
        }
        if (broken) {
            age_camp_span(w,f,camp,end,0,w->life_days-(minute-end)/1440.,true);
            if (camp_mutable(w,f)!=camp) return;
        }
        if (scheduled) tier_finish_tea(w,f,camp,scheduled,life_time(w,f,end));
        if (end==minute) return;
    }
}

static void tier_age_independents(MacroWorld *w,int64_t minute,int band,int first,int last,double deadline,
                                  QlcgDollLifeStats *stats) {
    QlcgDollLifeResident *arrivals=NULL;
    LifeTemperature temperature={0};
    struct QlcgDollLife *state=w->doll_life;
    uint32_t start=stats && state?state->independent_cursor[band]:0;
    bool exhausted=false;
    for (int pass=0;!exhausted && pass<(start?2:1);pass++) {
        QlcgDollLifeResident **link=&w->independent;
        while (*link) {
            QlcgDollLifeResident *r=*link;
            int tier=r->tier_ready?r->sim_tier:DOLL_TIER_T8;
            if (tier<first || tier>last || ((r->id<start)!=(pass==1))) {
                link=&r->next_independent;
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
            if (due && r->battle_opponent.id) tier_encounter(w,qlcg_doll_ref(w,-1,r->id),r,minute);
            if (due && state && stats) state->independent_cursor[band]=r->id+1;
            if (r->durability<=0 ||
                (due && !tier_advance_person(w,NULL,NULL,r,minute,&arrivals,&temperature,false)))
                remove_independent(w,link,r->sim_ready && r->last_sim_minute<minute?r->last_sim_minute:minute);
            else link=&r->next_independent;
        }
    }
    while (arrivals) {
        QlcgDollLifeResident *r=arrivals;
        arrivals=r->next_independent;
        if (tier_advance_person(w,NULL,NULL,r,minute,&arrivals,&temperature,false))
            add_independent(&w->independent,r);
        else {
            qlcg_doll_unplace(w,NULL,r);
            free(r);
        }
    }
}

static void age_independents(MacroWorld *w,int64_t before,int64_t elapsed) {
    QlcgDollLifeResident *arrivals=NULL;
    QlcgDollLifeResident **link=&w->independent;
    LifeTemperature temperature={0};
    while (*link) {
        QlcgDollLifeResident *r=*link;
        int64_t step=elapsed;
        if (r->gestation_minutes>0 && r->gestation_minutes<step) step=r->gestation_minutes;
        BodyTemperature ambient=body_temperature(w,NULL,r,&temperature);
        double loss=age_body(r,before,step,ambient,false,false,(DollQuality)w->opt.doll_quality);
        int64_t segment=before;
        if (loss<0 && r->gestation_minutes<0 && newborn(w,NULL,NULL,r,before+step,elapsed-step,&arrivals))
            finish_gestation(r);
        if (loss<0 && step<elapsed) {
            segment+=step;
            loss=age_body(r,segment,elapsed-step,ambient,false,false,(DollQuality)w->opt.doll_quality);
        }
        if (loss>=0) {
            remove_independent(w,link,segment+(int64_t)ceil(loss*LIFE_DAY_MINUTES));
        } else link=&r->next_independent;
    }
    while (arrivals) {
        QlcgDollLifeResident *r=arrivals;
        arrivals=r->next_independent;
        add_independent(&w->independent,r);
    }
}

double qlcg_doll_settled_time(const MacroWorld *w,double unix_ms) {
    if (w && w->opt.artificial_enabled && w->civ_economy && w->life_clock_ready && w->last_civ_day!=INT_MIN &&
        floor(unix_ms/86400000.)>w->last_civ_day) return w->life_minute*60000.;
    return unix_ms;
}

static void tier_calendar(MacroWorld *w,double unix_ms,bool flush) {
    int64_t minute;
    if (!clock_minute(unix_ms,&minute)) return;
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
    } else tier_age_independents(w,minute,0,DOLL_TIER_T0,DOLL_TIER_T8,INFINITY,NULL);
    for (int i=0;w->opt.artificial_enabled && w->doll_life && i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        QlcgDollLifeCamp *camp=camp_mutable(w,f);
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
            reclaim_pending(w,f,camp);
            for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
                QlcgDollLifeResident *r=camp->residents+j;
                if (r->battle_opponent.id) tier_encounter(w,qlcg_doll_ref(w,i,r->id),r,minute);
            }
            tier_age_camp(w,f,camp,camp->active_slots,minute,false);
            if (camp_mutable(w,f)==camp) qlcg_doll_buckets_day(w,f,camp,qlcg_doll_game_day(minute));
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
    if (w && w->armies) qlcg_armies_clock(w,unix_ms,false);
    else qlcg_doll_life_step(w,unix_ms,false);
}

void qlcg_doll_life_clock(MacroWorld *w,double unix_ms) {
    if (w && w->armies) qlcg_armies_clock(w,unix_ms,true);
    else qlcg_doll_life_step(w,unix_ms,true);
}

void qlcg_doll_life_step(MacroWorld *w,double unix_ms,bool flush) {
    if (w && w->doll_tiered) {tier_calendar(w,unix_ms,flush);return;}
    int64_t minute;
    if (!w || !clock_minute(unix_ms,&minute)) return;
    bool first=!w->life_clock_ready;
    int64_t before=first?minute:w->life_minute;
    if (!first && before==minute) return;
    w->life_minute=minute;w->life_clock_ready=true;
    int64_t elapsed=minute>before?minute-before:0;
    Inventory *bag=elapsed?w->active_host_inventory:NULL;
    QlcgDollRef host=bag?w->active_host:(QlcgDollRef){0};
    QlcgDollLifeResident *resident=bag?qlcg_doll_resolve(w,host,NULL,NULL):NULL;
    if (resident && resident->controlled) resident->inventory=*bag;
    else bag=NULL;
    double start=w->life_days;
    w->life_days+=elapsed/(double)LIFE_DAY_MINUTES;
    if (w->independent && elapsed>0) age_independents(w,before,elapsed);
    for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent) {
        r->last_sim_minute=minute;r->sim_ready=true;
    }
    for (int i=0;w->doll_life && i<w->faction_count;i++) {
        TerritoryFaction *f=&w->factions[i];
        if (!f->active || !w->opt.artificial_enabled) continue;
        QlcgDollLifeCamp *camp=camp_mutable(w,f);
        if (!camp) continue;
        if (minute<before) {
            for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->residents[j].task!=DOLL_LIFE_ROUTINE)
                camp->residents[j].until_minute+=minute-before;
            camp->last_minute+=minute-before;
            camp->last_move_ms=unix_ms;
        }
        if (elapsed) reclaim_pending(w,f,camp);
        if (elapsed && camp->active_slots) {
            age_camp(w,f,camp,before,elapsed,start);
            if (camp_mutable(w,f)==camp) for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j)) {
                camp->residents[j].last_sim_minute=minute;camp->residents[j].sim_ready=true;
            }
        }
        else if (!(camp->active_slots|camp->reclaim_slots) && qlcg_lot_abandon(w,f,start,unix_ms)) {
            qlcg_camp_nav_free(camp->nav);
            free(camp);w->doll_life->camp[i]=NULL;
        }
    }
    if (bag) {
        resident=qlcg_doll_resolve(w,host,NULL,NULL);
        if (resident && resident->controlled) *bag=resident->inventory;
        else if (!resident) inventory_reset(bag);
    }
    qlcg_lot_expire(w,w->life_days);
}

const QlcgDollType *qlcg_doll_resident_type(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    if (!r) return NULL;
    const QlcgDollLifeCamp *camp=f?qlcg_doll_life_camp_at(w,f->id):NULL;
    uint32_t slot=r->slot<QLCG_LIFE_RESIDENTS?1u<<r->slot:0;
    if ((!f && r->placed) || (camp && (camp->army_members&slot))) {
        const QlcgDollType *army=qlcg_army_member_type(w,f?f->id:-1,r);
        if (army) return army;
    }
    if (camp && (camp->caravan.members&slot)) {
        int role=qlcg_caravan_role(camp,r);
        return qlcg_doll_profession(DOLL_PROFESSION_CARAVAN,qlcg_doll_profession_degree(f),role,9,r->id);
    }
    return qlcg_doll_settlement_type(f,r->role,r->id);
}

bool qlcg_doll_life_sample(const QlcgDollCamp *layout,const QlcgDollLifeResident *r,double unix_ms,
                           int offset,QlcgDollSample *out) {
    if (!layout || !layout->faction || !r || !out) return false;
    const QlcgDollType *type=qlcg_doll_settlement_type(layout->faction,r->role,r->id);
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
        .day_kind=qlcg_doll_camp_day_kind(layout,unix_ms,offset),.scale=body.scale,.body=body};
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
static bool index_resident(MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,bool add) {
    return qlcg_doll_index(qlcg_infinite_find(w,r->plane_x,r->plane_z),qlcg_doll_ref(w,f?f->id:-1,r->id),add);
}
void qlcg_doll_unplace(MacroWorld *home,const TerritoryFaction *f,QlcgDollLifeResident *r) {
    if (!r->placed) return;
    index_resident(home,f,r,false);
    r->placed=false;
    if (f && home->placed_count>0) home->placed_count--;
}
bool qlcg_doll_reindex(MacroWorld *root) {
    size_t count=root->planes?root->planes->count:1;
    for (size_t t=0;t<count;t++) {
        MacroWorld *w=root->planes?root->planes->items[t]:root;
        for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent)
            if (r->placed && !index_resident(w,NULL,r,true)) return false;
        for (int f=0;w->placed_count && f<w->faction_count;f++) {
            const QlcgDollLifeCamp *c=qlcg_doll_life_camp_at(w,f);
            if (!c) continue;
            for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((c->active_slots&(1u<<i)) && c->residents[i].placed &&
                !index_resident(w,&w->factions[f],&c->residents[i],true)) return false;
        }
    }
    return true;
}
