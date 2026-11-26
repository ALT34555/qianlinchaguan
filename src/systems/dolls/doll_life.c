#include "../world/world_lot.h"
#include "../world/world_civ_warehouse.h"
#include "doll_life.h"
#include "doll_affordance.h"
#include "doll_wild.h"
#include "doll_family.h"
#include "doll_caravan.h"
#include "doll_watch.h"
#include "../world/world_infinite.h"
#include "../world/climate_season.h"
#include "../world/world_caves.h"
#include "../world/cave_ore.h"
#include "../world/cave_deposits.h"
#include "../world/faction_naming.h"
#include "../world/world_culture.h"
#include "../world/world_settlement.h"
#include "../world/model/building_model.h"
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
static const double life_budget_ms=2.5;
static const double tier_budget_ms[3]={1.5,.7,.3};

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
};

typedef struct {
    int64_t minute;
    int utc_day,day,clock,offset;
} LifeTime;
typedef struct {
    QlcgDollCamp camp;
    QlcgDollWatchContext route;
    QlcgCampNavCache *nav;
    QlcgSettlementPart tea;
    int chair_slot;
    float hearth_x,hearth_z,movement;
    bool has_tea,no_chair,t0_defer_move;
} LifeLayout;

static bool clock_minute(double unix_ms,int64_t *minute) {
    double t=floor(unix_ms/60000.0);
    if (!isfinite(t) || t<((double)INT_MIN+1)*LIFE_DAY_MINUTES ||
        t>((double)INT_MAX-2440588)*LIFE_DAY_MINUTES) return false;
    *minute=(int64_t)t;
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
static QlcgDollLifeResident *resident_at(QlcgDollLifeCamp *camp,uint32_t id);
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
        .will=1000,.satiety=600,.energy=800,.social=550,.temperature=37,.seat_slot=-1,.home_slot=-1};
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
    if (job>=0 && fm->occupations[job]) fm->occupations[job]--;
    retire_resident(w,f,camp,slot);
    camp->active_slots&=~(1u<<slot);
    camp->revision++;
    qlcg_doll_repair_links(camp);
    qlcg_civ_population_changed(w,fm);
    if (!camp->active_slots) {
        fm->leader_id=0;fm->leader_name[0]=0;
        w->territory_revision++;
    } else if (fm->leader_id && !resident_at(camp,fm->leader_id)) {
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
            elect_leader(w,fm,camp->residents+i);
            w->territory_revision++;
            break;
        }
    }
}

static void sync_population(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];memcpy(remaining,f->occupations,sizeof(remaining));
    unsigned mask=0;
    for (int pass=0;pass<2;pass++) for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *r=&camp->residents[i];
        int job=qlcg_doll_job(r->role);
        if (!(camp->active_slots&(1u<<i)) || !r->id || job<0) continue;
        bool keep=(camp->caravan.members&(1u<<i)) || qlcg_doll_named(r) || r->combat.struck || r->gestation_minutes ||
                  r->controlled || r->id==f->leader_id;
        if (keep!=(pass==0) || remaining[job]<=0) continue;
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
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots & ~camp->caravan.members)&(1u<<i)) {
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
    if (!w) return;
    qlcg_caravan_free_sites(w);
    qlcg_doll_family_free(w);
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
    free(w->doll_life);
    w->doll_life=NULL;
}
QlcgDollLifeStats qlcg_doll_life_stats(const MacroWorld *w) {
    return w && w->doll_life?w->doll_life->stats:(QlcgDollLifeStats){0};
}

static void layout_for(const MacroWorld *w,const TerritoryFaction *f,LifeLayout *layout) {
    *layout=(LifeLayout){.chair_slot=-1};
    qlcg_doll_prepare_camp(w,f,&layout->camp);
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
        r->x=sample.x;r->z=sample.z;r->yaw=sample.yaw;r->routine_state=(uint8_t)sample.state;r->indoor=sample.indoor&&rooms>0;
        if (sample.indoor && rooms) {
            r->x=layout->parts[r->home].x;r->z=layout->parts[r->home].z;
        }
    }
}

static void seed_residents(const QlcgDollCamp *layout,LifeTime time,QlcgDollLifeCamp *camp) {
    int rooms=0;
    while (rooms<layout->part_count) {
        const QlcgBuildingModel *model=qlcg_lot_model(layout->parts[rooms].model);
        if (!model || model->kind!=QLCG_BUILDING_ROOM) break;
        rooms++;
    }
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) setup_resident(camp->residents+i,layout,time,i,rooms);
    if (camp->residents[0].id==layout->faction->leader_id)
        snprintf(camp->residents[0].name,sizeof(camp->residents[0].name),"%s",layout->faction->leader_name);
}

void qlcg_doll_life_seed_residents(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    QlcgDollCamp layout;
    qlcg_doll_prepare_camp(w,f,&layout);
    seed_residents(&layout,life_time(w,f,camp->last_minute),camp);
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
    seed_residents(&layout->camp,time,camp);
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
    r->yaw=pose.yaw;r->indoor=pose.indoor;r->routine_state=(uint8_t)pose.state;
    const QlcgLot *lot=qlcg_lot_local(w,r->home_cx,r->home_cz);
    if (lot) for (int j=0;j<lot->count;j++) {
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
        if (!(camp->caravan.members&(1u<<i)) && !r->family_id && !r->gestation_minutes && qlcg_doll_adult(r) &&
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
static void routine(QlcgDollLifeResident *r) {
    r->task=DOLL_LIFE_ROUTINE;r->resume_task=DOLL_LIFE_ROUTINE;r->reason=DOLL_LIFE_SCHEDULE;
    r->target=DOLL_LIFE_NO_TARGET;r->until_minute=0;r->aid_target=0;
    r->seat_slot=-1;r->nav_count=0;r->nav_index=0;r->walk_arrived=false;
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
static void use_minutes(MacroWorld *w,QlcgDollLifeResident *r,int elapsed,bool ration,bool dormant) {
    r->satiety=add_need(r->satiety,-elapsed);
    if (!r->controlled && r->satiety<=625) {
        qlcg_doll_auto_eat(w,r,true);
        while (r->satiety<=350 && qlcg_doll_auto_eat(w,r,false)) {}
    }
    if (dormant && ration && r->satiety<500) r->satiety=650;
    bool sleeping=r->indoor || (!r->moving && r->routine_state==DOLL_STATE_SLEEP);
    int energy=sleeping?4*elapsed:dormant?elapsed:-elapsed;
    r->energy=add_need(r->energy,energy);
}
static void distant_care(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,int64_t elapsed);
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
        use_minutes(w,r,minutes,ration,true);
        r->social=add_need(r->social,-minutes/4);
        if (r->gestation_minutes && qlcg_doll_in_danger(r)) risk=true;
        changed=true;
    }
    if (distant && elapsed) distant_care(w,f,camp,time,elapsed);
    camp->last_minute=time.minute;
    if (changed) camp->revision++;
    if (risk) age_camp_span(w,f,camp,time.minute,0,w->life_days,true);
}
static void start_task(QlcgDollLifeResident *r,QlcgDollLifeTask task,QlcgDollLifeReason reason,
                       QlcgDollLifeTarget target,int64_t until) {
    r->resume_task=r->task;
    r->task=(uint8_t)task;r->reason=(uint8_t)reason;r->target=(uint8_t)target;
    r->until_minute=until;r->moving=true;r->walk_arrived=false;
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
static bool walk_to(const LifeLayout *layout,QlcgDollLifeResident *r,float x,float z,float yaw) {
    r->walk_arrived=false;
    if (r->indoor) {
        if (layout->nav && r->home_slot>=0 && r->home_slot<layout->nav->slot_count &&
            layout->nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE) {
            const QlcgAffordance *hs=layout->nav->slots+r->home_slot;
            r->x=hs->entry_x;r->z=hs->entry_z;
        } else if (r->home<layout->camp.part_count) home_door(layout,r->home,&r->x,&r->z);
        r->indoor=false;
        r->door_blend=1.f;
    }
    r->walk_x=x;r->walk_z=z;r->walk_yaw=yaw;
    bool deferred=layout->t0_defer_move && r->pipe_tier==DOLL_PIPE_T0;
    float dx=x-r->x,dz=z-r->z,d2=dx*dx+dz*dz;
    if (d2<=(deferred?.22f*.22f:1e-6f)) {
        r->x=x;r->z=z;r->yaw=yaw;r->nav_count=0;r->moving=false;
        return true;
    }
    if (!r->nav_count || hypotf(r->nav_x[r->nav_count-1]-x,r->nav_z[r->nav_count-1]-z)>.35f) {
        r->nav_count=(uint8_t)qlcg_camp_nav_route(layout->nav,r->x,r->z,x,z,r->nav_x,r->nav_z,8);
        r->nav_index=0;
    } else {
        r->nav_x[r->nav_count-1]=x;r->nav_z[r->nav_count-1]=z;
    }
    if (deferred) {r->moving=true;return false;}
    float remaining=layout->movement*qlcg_doll_leg_speed(&r->combat);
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
static bool resident_has_room(const LifeLayout *layout,const QlcgDollLifeResident *r) {
    if (r->home>=QLCG_SETTLEMENT_PARTS && !r->home_bound) return false;
    if (layout->nav && ((r->home_slot>=0 && r->home_slot<layout->nav->slot_count &&
        layout->nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE) ||
        qlcg_camp_find_slot(layout->nav,AFF_RABBIT_HOLE,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f)>=0))
        return true;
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
    if (r->home>=QLCG_SETTLEMENT_PARTS && !r->home_bound) {
        r->moving=false;r->indoor=false;r->routine_state=DOLL_STATE_SLEEP;return;
    }
    int hole=layout->nav?qlcg_camp_resolve_home(layout->nav,camp,r):-1;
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
static void act_routine(const LifeLayout *layout,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                        const QlcgDollSample *sample,bool guard) {
    if (sample->indoor || (sample->state==DOLL_STATE_WATCH&&!guard)) {
        sleep_inside(layout,camp,r);
        return;
    }
    float lane=sample->state==DOLL_STATE_CRAFT?0:((float)(r->slot%12/QLCG_DOLL_RESIDENTS)-1.5f)*.85f;
    float x=sample->x-lane*layout->camp.sine,z=sample->z+lane*layout->camp.cosine;
    r->routine_state=(uint8_t)sample->state;
    if (!walk_to(layout,r,x,z,sample->yaw) && sample->state==DOLL_STATE_CRAFT) r->routine_state=DOLL_STATE_WALK;
}

static void guard_schedule(QlcgDollLifeCamp *camp,LifeTime time) {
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
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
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
    if (guard->energy>=220) return;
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
    return r && !r->controlled && !r->placed && r->role!=DOLL_ROLE_PRIEST && !qlcg_doll_work_blocked(r) &&
        qlcg_doll_adult(r) && r->task==DOLL_LIFE_ROUTINE &&
        r->tea_day!=time.day && r->energy>=330 && r->satiety>=160;
}
static void choose_task(QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r,
                        LifeTime time,bool ration,bool working) {
    if (r->task!=DOLL_LIFE_ROUTINE || r->id==camp->guard_owner) return;
    if (r->energy<220) {
        start_task(r,DOLL_LIFE_REST,DOLL_LIFE_TIRED,DOLL_LIFE_HOME,time.minute+75);
    } else if (ration && r->satiety<=625 && r->meal_day!=time.day && time.clock>=360 && time.clock<1260) {
        start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,DOLL_LIFE_HEARTH,time.minute+12);
    } else if (r->role==DOLL_ROLE_GATHER && working) {
        for (int i=0;i<QLCG_CIV_FARMS;i++) if (camp->crops[i].pending && plot_for(&layout->camp,i) &&
            !harvest_assigned(camp,i)) {
            r->work_plot=(uint8_t)i;
            start_task(r,DOLL_LIFE_HARVEST,DOLL_LIFE_CROP_READY,DOLL_LIFE_FIELD,time.minute+8);
            return;
        }
    }
    if (time.clock<780 || time.clock>=1200 || r->social>530 || !tea_possible(r,time)) return;
    QlcgDollLifeResident *partner=resident_at(camp,r->partner_id);
    if (!tea_possible(partner,time) || partner->id==camp->guard_owner) return;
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
static void finish_tea(MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                       QlcgDollLifeResident *r,QlcgDollLifeResident *mate,LifeTime time) {
    r->social=add_need(r->social,500);mate->social=add_need(mate->social,500);
    r->closeness=add_need(r->closeness,130);mate->closeness=add_need(mate->closeness,130);
    r->tea_day=mate->tea_day=time.day;
    camp->teas++;
    if (r->closeness>=520 && mate->closeness>=520 && !r->gestation_minutes && !mate->gestation_minutes &&
        qlcg_civ_npc_count(w,layout->camp.faction)<QLCG_LIFE_RESIDENTS) {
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
        if (!r->moving && !mate->moving) finish_tea(w,camp,layout,r,mate,time);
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
    if (!r->moving && !mate->moving) finish_tea(w,camp,layout,r,mate,time);
    else if (time.minute-r->until_minute<75) return;
    routine(r);routine(mate);
}
static void harvest_step(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                          QlcgDollLifeResident *r,LifeTime time) {
    if (!camp->crops[r->work_plot].pending) {routine(r);return;}
    const QlcgFarmPlot *plot=plot_for(&layout->camp,r->work_plot);
    if (r->target==DOLL_LIFE_FIELD && plot) {
        float x=(float)(plot->cx-f->cx)*CHUNK_SIZE+plot->work_x;
        float z=(float)(plot->cz-f->cz)*CHUNK_SIZE+plot->work_z;
        bool approaching=r->moving!=0;
        if (!walk_to(layout,r,x,z,plot->yaw)) {
            if (time.minute-r->until_minute>=150) routine(r);
            return;
        }
        if (approaching) r->until_minute=time.minute+8;
        if (time.minute<r->until_minute) return;
        r->target=DOLL_LIFE_GRANARY;r->moving=true;
        return;
    }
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
static void resume_territory_care(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp) {
    if (!w->placed_count) return;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&~camp->caravan.members)&(1u<<i)) {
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
static void priest_step(const MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,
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
            act_routine(layout,camp,priest,&sample,false);
        return;
    }
    bool continuing=priest->task==DOLL_LIFE_MINISTER && priest->aid_target==patient->id && !priest->moving;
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
        int minutes=(int)fmin(QLCG_LIFE_NEED_MAX,fmax(0,(double)(time.minute-camp->last_minute)));
        patient->will=(uint16_t)qlcg_clampi(patient->will+4*minutes,0,DOLL_PRIEST_AID_END);
        int drop=4*minutes;
        patient->will_shock=(uint16_t)(patient->will_shock>drop?patient->will_shock-drop:0);
        if (patient->will>=DOLL_PRIEST_AID_END) routine(priest);
    }
}
static void distant_care(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,int64_t elapsed) {
    LifeLayout layout;
    bool ready=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->placed || r->controlled || r->combat.unconscious ||
            (r->role!=DOLL_ROLE_PRIEST && r->task!=DOLL_LIFE_RECOVER && !qlcg_doll_work_blocked(r)) ||
            inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) continue;
        if (!ready) {layout_for(w,f,&layout);layout.movement=(float)fmin(768,elapsed*2.4);ready=true;}
        if (!recovery_step(w,camp,&layout,r) && r->role==DOLL_ROLE_PRIEST) priest_step(w,camp,&layout,r,time);
    }
}
static void advance_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                             QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (r->combat.unconscious ||
        inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) {
        r->moving=false;
        return;
    }
    bool storm=camp->cave_storm;
    if (cave_resident(w,f,camp,layout,r,time,storm,time.clock>=420 && time.clock<1080)) return;
    if (recovery_step(w,camp,layout,r)) return;
    if (r->role==DOLL_ROLE_PRIEST) {priest_step(w,camp,layout,r,time);return;}
    if (!qlcg_doll_adult(r)) {advance_child(r,layout,time);return;}
    QlcgDollSample sample;
    int schedule_role=r->id==camp->guard_owner?DOLL_ROLE_PATROL:r->role;
    if (!qlcg_doll_sample_resident(&layout->camp,r->slot,schedule_role,r->id,time.minute*60000.0,time.offset,&sample)) return;
    bool working=sample.state==DOLL_STATE_WORK || (time.clock>=420 && time.clock<1080);
    choose_task(camp,layout,r,time,ration,working);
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
        if (!r->moving && r->energy>=680 && time.minute>=r->until_minute) routine(r);
        break;
    }
    case DOLL_LIFE_MEAL: {
        float angle=r->slot*(QLCG_TAU/QLCG_LIFE_RESIDENTS);
        bool approaching=r->moving || r->walk_arrived;
        bool arrived=walk_to(layout,r,layout->hearth_x+cosf(angle)*1.35f,layout->hearth_z+sinf(angle)*1.35f,-angle-QLCG_PI*.5f);
        if (arrived && approaching) r->until_minute=time.minute+12;
        if (arrived && time.minute>=r->until_minute && ration) {
            r->satiety=QLCG_LIFE_NEED_MAX;r->meal_day=time.day;camp->meals++;
            if ((camp->active_slots&~(1u<<r->slot))!=0) r->social=add_need(r->social,120);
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
        act_routine(layout,camp,r,&sample,r->id==camp->guard_owner);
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

static void materialize_camp_residents(QlcgCampNavCache *nav,QlcgDollLifeCamp *camp,LifeTime time) {
    if (!nav || !camp) return;
    bool night=time.clock<360 || time.clock>=1260;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed) continue;
        r->nav_count=0;r->nav_index=0;
        if (night && r->id!=camp->guard_owner && (r->home<QLCG_SETTLEMENT_PARTS || r->home_bound)) {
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
                         const QlcgDollViewScope *scope,float dt) {
    if (!w || !f || !camp || dt<=0) return;
    QlcgCampNavCache *nav=camp->nav?camp->nav:qlcg_camp_nav_sync(w,f,camp);
    float cdt=fminf(dt,.1f);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        if (!(camp->active_slots&(1u<<i))) continue;
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed || r->pipe_tier!=DOLL_PIPE_T0 || r->combat.unconscious) continue;
        if (r->door_blend>0 && !r->indoor) r->door_blend=fmaxf(0.f,r->door_blend-cdt*2.85f);
        if (r->indoor || !r->moving) continue;
        float speed=2.4f*qlcg_doll_trait_dexterity(r->id)*qlcg_doll_leg_speed(&r->combat);
        if (!r->energy) speed*=0.65f;
        else if (r->energy<200) speed*=0.85f;
        if (!qlcg_doll_adult(r)) speed=fminf(speed*.55f,2.f);
        else if (r->task==DOLL_LIFE_ROUTINE && r->routine_state==DOLL_STATE_RUN) speed*=1.6f;
        float gx=r->nav_count>0 && r->nav_index<r->nav_count?r->nav_x[r->nav_index]:r->walk_x;
        float gz=r->nav_count>0 && r->nav_index<r->nav_count?r->nav_z[r->nav_index]:r->walk_z;
        float nx=gx,nz=gz;
        QlcgDollWatchContext obs={0};
        if (nav) obs.obstacle_count=qlcg_camp_nav_obstacles_near(nav,r->x,r->z,6.f,obs.obstacles,QLCG_WATCH_OBSTACLES);
        bool direct=obs.obstacle_count?qlcg_doll_detour(&obs,r->x,r->z,gx,gz,&nx,&nz):true;
        float dx=nx-r->x,dz=nz-r->z,d=hypotf(dx,dz);
        float vx=d>.001f?(dx/d)*speed:0.f,vz=d>.001f?(dz/d)*speed:0.f;
        float cd_x=scope?qlcg_camp_wrap_dx(w,f->wx+r->x-scope->cam_x):0.f;
        float cd_z=scope?(f->wz+r->z-scope->cam_z):0.f;
        if (hypotf(cd_x,cd_z)<=96.f) {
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
                if (isfinite(th) && qlcg_region_water_at(scope->region,rx,rz)>th+0.45f) ok=false;
            }
            if (ok) {r->x=mx;r->z=mz;r->yaw=atan2f(vx,vz);}
            if (direct && r->nav_index+1<r->nav_count && hypotf(gx-r->x,gz-r->z)<=.35f) r->nav_index++;
        } else if (r->nav_index+1<r->nav_count) {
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
            qlcg_camp_nav_clear_usage(layout.nav);
            layout.chair_slot=qlcg_camp_seat_at(layout.nav,camp->chair_x,camp->chair_z,.35f);
            if (camp->chair_owner) qlcg_camp_nav_mark_used(layout.nav,layout.chair_slot,camp->chair_owner);
            const QlcgDollLifeResident *host=qlcg_doll_resolve(w,w->active_host,NULL,NULL);
            if (host && host->controlled && host->placed && host->plane_x==w->opt.plane_x && host->plane_z==w->opt.plane_z) {
                float x=qlcg_camp_wrap_dx(w,host->wx-f->wx),z=host->wz-f->wz;
                qlcg_camp_nav_mark_used(layout.nav,qlcg_camp_seat_at(layout.nav,x,z,.45f),host->id);
            }
            for (int ri=0;ri<QLCG_LIFE_RESIDENTS;ri++) {
                if (!(camp->active_slots&(1u<<ri))) continue;
                QlcgDollLifeResident *rr=camp->residents+ri;
                if (rr->task==DOLL_LIFE_TEA && rr->seat_slot>=0)
                    qlcg_camp_nav_mark_used(layout.nav,rr->seat_slot,rr->id);
                if (qlcg_doll_named(rr) && rr->home_slot<0 && !rr->placed &&
                    (rr->home<QLCG_SETTLEMENT_PARTS || rr->home_bound))
                    qlcg_camp_resolve_home(layout.nav,camp,rr);
                if (rr->indoor && !rr->placed) qlcg_camp_nav_mark_used(layout.nav,rr->home_slot,rr->id);
            }
            if (prev_tier>=DOLL_LIFE_MID) materialize_camp_residents(layout.nav,camp,time);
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
    int social_elapsed=(int)(time.minute/4-camp->last_minute/4);
    bool risk=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (!(camp->active_slots&(1u<<i))) continue;
        if (r->controlled || r->placed) {
            if (r->task!=DOLL_LIFE_ROUTINE) r->until_minute+=elapsed;
            continue;
        }
        int prior_social=r->social;
        use_minutes(w,r,elapsed,ration,!qlcg_doll_adult(r) || r->role==DOLL_ROLE_PRIEST);
        r->social=add_need(prior_social,-social_elapsed);
        if (r->gestation_minutes && qlcg_doll_in_danger(r)) risk=true;
    }
    if (risk) {
        age_camp_span(w,f,camp,time.minute,0,w->life_days,true);
        if (!camp_mutable(w,f)) return;
    }
    guard_schedule(camp,time);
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

void qlcg_doll_life_update_view(MacroWorld *w,double unix_ms,double real_dt,
                                int player_cx,int player_cz,const QlcgDollViewScope *scope) {
    int64_t minute;
    if (w) qlcg_doll_life_clock(w,unix_ms);
    if (!w || !clock_minute(unix_ms,&minute)) return;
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
                    step_t0_camp(w,f,camp,scope,(float)real_dt);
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
                if (camp) step_t0_camp(w,f,camp,scope,(float)real_dt);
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
    return w->lots && local_position(w,f,r,&x,&z) && qlcg_lot_on_altar(w,f,x,z);
}
typedef struct { float ambient; bool sheltered; } BodyTemperature;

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

static double age_body(QlcgDollLifeResident *r,int64_t from,int64_t minutes,BodyTemperature temperature,
                       bool travelling,bool altar,DollQuality quality) {
    check_miscarriage(r,from);
    if (r->durability<=0) return 0;
    if (!minutes) return -1;
    float ambient=temperature.ambient;
    if (ambient<20.f) {
        float warmth=qlcg_doll_clothing_warmth(&r->inventory);
        if (warmth>0) ambient=fminf(20.f,ambient+warmth);
    }
    float target=37+.1f*(ambient-20)*(r->indoor || temperature.sheltered?.5f:1.f);
    bool adapting=r->controlled || (r->placed && !travelling);
    bool activity=r->controlled && r->active_motion;
    bool company=r->controlled && r->company;
    bool keep_eating=adapting && (r->controlled?inventory_has_auto_eat(&r->inventory):inventory_has_items(&r->inventory));
    int64_t lived=0;
    while (minutes>0) {
        bool sheltered_rest=altar || r->indoor || (!r->moving && r->routine_state==DOLL_STATE_SLEEP);
        int64_t step=qlcg_doll_combat_span_for(r,minutes,sheltered_rest);
        bool social_changes=company?r->social<QLCG_LIFE_NEED_MAX:r->social>0;
        bool energy_changes=activity?r->energy>0:r->energy<QLCG_LIFE_NEED_MAX;
        if ((adapting && (r->satiety || social_changes || energy_changes || keep_eating)) ||
            (altar && r->will<QLCG_LIFE_NEED_MAX) || changing_thermal_wear(r->temperature,target)) step=1;
        int64_t minute=from+lived;
        if (!altar && step>1) {
            int goal=qlcg_doll_will_target(r);
            bool moves=(r->will<goal && goal>=720 && !qlcg_doll_in_danger(r)) ||
                (r->will>goal && will_under_stress(r)) || r->will_shock || r->combat.bleeding;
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
                int goal=qlcg_doll_will_target(r);
                if (r->will<goal && goal>=720 && !qlcg_doll_in_danger(r))
                    r->will=(uint16_t)qlcg_clampi((int)r->will+change,0,goal);
                else if (r->will>goal && will_under_stress(r))
                    r->will=(uint16_t)qlcg_clampi((int)r->will-change,goal,QLCG_LIFE_NEED_MAX);
            }
        }
        if (adapting && step==1) {
            bool social_tick=elapsed_ticks(minute,1,3)!=0;
            if (activity || social_tick) r->satiety=add_need(r->satiety,-1);
            if (keep_eating && r->satiety<=625 && !qlcg_doll_auto_eat(NULL,r,true)) {
                if (r->controlled) keep_eating=false;
                else if (r->satiety<=350) keep_eating=qlcg_doll_auto_eat(NULL,r,false);
            }
            r->energy=add_need(r->energy,activity?-1:4);
            if (social_tick) r->social=add_need(r->social,company?1:-1);
            check_miscarriage(r,minute+1);
            if (r->durability<=0) return (lived+1)/(double)LIFE_DAY_MINUTES;
        }
        if (adapting && !r->controlled)
            r->routine_state=r->energy<680?DOLL_STATE_SLEEP:DOLL_STATE_WATCH;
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

static float local_temperature(const MacroWorld *w,int cell) {
    QlcgClimateSeason climate;
    qlcg_climate_season_at(w,cell,w->plant_calendar,&climate);
    return climate.temperature;
}
typedef struct { const MacroWorld *world; int cell; float value; } LifeTemperature;
static BodyTemperature body_temperature(const MacroWorld *home,const TerritoryFaction *f,const QlcgDollLifeResident *r,
                                        LifeTemperature *last) {
    const MacroWorld *place=r->placed?qlcg_infinite_find(home,r->plane_x,r->plane_z):home;
    if (!place || !place->cell_count) return (BodyTemperature){20};
    float x=r->placed || !f?r->wx:f->wx+r->x;
    float z=r->placed || !f?r->wz:f->wz+r->z;
    int cell=qlcg_world_cell_at_wxz(place,x,z);
    float value;
    if (last && last->world==place && last->cell==cell) value=last->value;
    else {
        value=local_temperature(place,cell);
        if (last) *last=(LifeTemperature){place,cell,value};
    }
    BodyTemperature result={value};
    if(r->placed || r->cave_feet) {
        float y=r->eye_y;
        if(!r->placed) {
            const QlcgDollType *type=qlcg_doll_type_for(r->role,r->id);
            y=r->cave_y+.94f*qlcg_doll_body_height(qlcg_doll_body(r,type));
        }
        result.ambient=qlcg_cave_ambient_temperature(NULL,place,x,y,z,value,&result.sheltered);
    }
    return result;
}
static BodyTemperature camp_body_temperature(const MacroWorld *w,const TerritoryFaction *f,
                                             const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *r,
                                             LifeTemperature *last) {
    BodyTemperature result=body_temperature(w,f,r,last);
    if ((camp->caravan.members&(1u<<r->slot)) && !r->controlled) {
        if (camp->caravan.storm && !result.sheltered && !r->indoor) result.ambient-=4.f;
        if (camp->caravan.heated) result.ambient+=qlcg_clampf(14.f-result.ambient,0,8.f);
    }
    return result;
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
                         (camp->caravan.members&(1u<<i))!=0,at_friendly_altar(w,f,r),(DollQuality)w->opt.doll_quality);
    }
    while (camp->active_slots) {
        double event=INFINITY;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&(1u<<i)) && loss[i]>=0)
            event=fmin(event,loss[i]);
        if (!isfinite(event)) return;
        uint32_t broken=0;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&(1u<<i)) && loss[i]>=0 && loss[i]<=event+1e-10) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (r->controlled && w->opt.play_mode==PLAY_MODE_SURVIVAL) f->rebuilding_host=true;
            int job=qlcg_doll_job(r->role);
            if (job>=0 && f->occupations[job]) f->occupations[job]--;
            retire_resident(w,f,camp,i);
            camp->active_slots&=~(1u<<i);
            broken|=1u<<i;
        }
        qlcg_caravan_remove(w,camp,broken,true);
        qlcg_doll_repair_links(camp);camp->revision++;
        qlcg_civ_population_changed(w,f);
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
            if (!f->additional_residents && !camp->reclaim_slots && qlcg_lot_abandon(w,f,start+event,(from+event*LIFE_DAY_MINUTES)*60000.0)) {
                qlcg_camp_nav_free(camp->nav);
                free(camp);w->doll_life->camp[f->id]=NULL;
            } else {
                f->leader_id=0;f->leader_name[0]=0;
                w->territory_revision++;
            }
            return;
        }
        if (resident_at(camp,f->leader_id)) continue;
        QlcgDollLifeResident *best=NULL;
        double highest=-1,minutes=event*LIFE_DAY_MINUTES;
        int64_t whole=(int64_t)floor(minutes);
        uint32_t local=camp->active_slots&~camp->caravan.members;
        if (!local) qlcg_caravan_recall(w,camp);
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
            if (local && !(local&(1u<<i))) continue;
            QlcgDollLifeResident *r=camp->residents+i;
            double left=r->durability;
            if (losses_possible) {
                QlcgDollLifeResident at=original[i];
                bool travelling=(camp->caravan.members&(1u<<i))!=0;
                age_body(&at,from,whole,camp_body_temperature(w,f,camp,&at,&temperature),
                         travelling,at_friendly_altar(w,f,&at),(DollQuality)w->opt.doll_quality);
                left=at.durability-(minutes-whole)*body_wear_rate(&at,(DollQuality)w->opt.doll_quality);
            }
            if (!best || left>highest || (left==highest && r->id<best->id)) {highest=left;best=r;}
        }
        elect_leader(w,f,best);w->territory_revision++;
    }
}

static void remove_independent(MacroWorld *w,QlcgDollLifeResident **link) {
    QlcgDollLifeResident *r=*link;
    qlcg_doll_unplace(w,NULL,r);
    *link=r->next_independent;
    free(r);
}

int qlcg_doll_strike_item(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,InventoryItem weapon,
                          int power,uint32_t roll,double unix_ms) {
    MacroWorld *home=NULL;
    int faction=-1;
    QlcgDollLifeResident *r=qlcg_doll_resolve(world,target,&home,&faction);
    if (home && (!home->life_clock_ready || floor(unix_ms/60000.)!=home->life_minute)) {
        qlcg_doll_life_clock(home,unix_ms);
        r=qlcg_doll_resolve(world,target,&home,&faction);
    }
    if (!r && home && faction>=0 && qlcg_doll_life_ensure_resident(home,home->factions+faction,target.id,unix_ms))
        r=qlcg_doll_member(home,faction,target.id);
    if (!r || r->controlled) return 0;
    DollQuality q=home?(DollQuality)home->opt.doll_quality:DOLL_QUALITY_NORMAL;
    int damage=qlcg_doll_combat_hit_ex(r,part,power,qlcg_doll_damage_type(weapon),
                                       qlcg_doll_armor_pen(weapon),q,roll);
    if (!damage) return 0;
    bool own=faction>=0 && home->factions[faction].is_player;
    if (!inventory_scope_applies(home->inventory_rules.no_wear,false,own)) {
        inventory_wear_equipped(&r->inventory,qlcg_doll_armor_slot(part),INV_WEAR_POINT);
    }
    if (r->durability>0) return damage;
    if (faction>=0) {
        TerritoryFaction *f=home->factions+faction;
        age_camp_span(home,f,camp_mutable(home,f),home->life_minute,0,home->life_days,true);
    } else {
        QlcgDollLifeResident **link=&home->independent;
        while (*link!=r) link=&(*link)->next_independent;
        remove_independent(home,link);
    }
    return damage;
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
            const QlcgDollType *type=qlcg_doll_type_for(mother->role,mother->id);
            ground=mother->eye_y-qlcg_doll_body_height(qlcg_doll_body(mother,type))*.94f;
        } else if (place->height) ground=qlcg_sample_macro_height(place,child->wx,child->wz);
        const QlcgDollType *type=qlcg_doll_type_for(child->role,child->id);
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
                step=camp->caravan.members?1:qlcg_doll_combat_span(&r->combat,step);
            }
            shortest=fmin(shortest,r->durability-(r->gestation_minutes?QLCG_DOLL_GESTATION_DAYS:0));
            if (r->gestation_minutes) pregnancies|=1u<<i;
            if (r->gestation_minutes>0 && r->gestation_minutes<step) step=r->gestation_minutes;
            if (camp->caravan.members&(1u<<i)) {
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

static void age_independents(MacroWorld *w,int64_t before,int64_t elapsed) {
    QlcgDollLifeResident *arrivals=NULL;
    QlcgDollLifeResident **link=&w->independent;
    LifeTemperature temperature={0};
    while (*link) {
        QlcgDollLifeResident *r=*link;
        int64_t step=elapsed;
        if (r->gestation_minutes>0 && r->gestation_minutes<step) step=r->gestation_minutes;
        BodyTemperature ambient=body_temperature(w,NULL,r,&temperature);
        bool lost=age_body(r,before,step,ambient,false,false,(DollQuality)w->opt.doll_quality)>=0;
        if (!lost && r->gestation_minutes<0 && newborn(w,NULL,NULL,r,before+step,elapsed-step,&arrivals))
            finish_gestation(r);
        if (!lost && step<elapsed) lost=age_body(r,before+step,elapsed-step,ambient,false,false,(DollQuality)w->opt.doll_quality)>=0;
        if (lost) {
            remove_independent(w,link);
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

void qlcg_doll_life_clock(MacroWorld *w,double unix_ms) {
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
        if (elapsed && camp->active_slots) age_camp(w,f,camp,before,elapsed,start);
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

bool qlcg_doll_life_sample(const QlcgDollCamp *layout,const QlcgDollLifeResident *r,double unix_ms,
                           int offset,QlcgDollSample *out) {
    if (!layout || !layout->faction || !r || !out) return false;
    const QlcgDollType *type=qlcg_doll_type_for(r->role,r->id);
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
        .moving=r->moving && !r->combat.unconscious,.indoor=r->indoor,.type_id=type->id,.type_name=type->name,.type=type,
        .day_kind=qlcg_doll_camp_day_kind(layout,unix_ms,offset),.scale=body.scale,.body=body};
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
