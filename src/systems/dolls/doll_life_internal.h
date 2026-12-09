#ifndef QLCG_DOLL_LIFE_INTERNAL_H
#define QLCG_DOLL_LIFE_INTERNAL_H

#include "doll_life.h"
#include "doll_affordance.h"
#include "doll_tier.h"
#include "doll_wild.h"

enum { LIFE_DAY_MINUTES=1440, NEED_RATE_UNIT=1200, PRAYER_MINUTES=5 };
enum { LUNCH_START=690, LUNCH_END=780, DINNER_START=1050, DINNER_END=1120 };
#define LIFE_BUDGET_MS 2.5

typedef struct {
    MacroWorld *home;
    int faction;
    bool keep_materialized;
    uint32_t masks[DOLL_TIER_T9];
    uint32_t movement;
    bool layout_ready,nav_ready,crops_checked;
} TierCamp;

typedef struct {
    QlcgDollLifeResident **members;
    size_t count,capacity;
} IndependentBand;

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
    bool jumping;
    int64_t classified_hour;
    uint64_t tier_revision;
    unsigned tier_cursor[DOLL_TIER_COUNT];
    uint32_t independent_cursor[4];
    IndependentBand independent_bands[4];
    bool independent_bands_ready;
    TierCamp *tier_camps;
    size_t tier_camp_count,tier_camp_capacity;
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

/* 日常与营地 */
bool qlcg_life_clock_minute(double unix_ms,int64_t *minute);
int qlcg_life_minute_of_day(int64_t minute);
LifeTime qlcg_life_time(const MacroWorld *w,const TerritoryFaction *f,int64_t minute);
struct QlcgDollLife *qlcg_life_state(MacroWorld *w);
QlcgDollLifeCamp *qlcg_life_camp_mutable(const MacroWorld *w,const TerritoryFaction *f);
QlcgDollLifeResident qlcg_life_make_camp_body(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot);
void qlcg_life_reclaim_pending(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp);
void qlcg_life_retire_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int slot);
void qlcg_life_discard_tier_layout(QlcgDollLifeCamp *camp);
QlcgDollLifeResident *qlcg_life_resident_at(QlcgDollLifeCamp *camp,uint32_t id);
void qlcg_life_layout_for(const MacroWorld *w,const TerritoryFaction *f,LifeLayout *layout);
void qlcg_life_sync_chair(QlcgDollLifeCamp *camp,const LifeLayout *layout);
void qlcg_life_sync_nav_usage(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeLayout *layout);
QlcgDollLifeResident *qlcg_life_move_town_resident(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                                 int index,int slot,double unix_ms);
void qlcg_life_add_independent(MacroWorld *w,QlcgDollLifeResident **list,QlcgDollLifeResident *r);
QlcgDollLifeResident *qlcg_life_make_independent(MacroWorld *w);
void qlcg_life_routine(QlcgDollLifeResident *r);
bool qlcg_life_deliver(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,int plot);
uint16_t qlcg_life_add_need(int value,int delta);
int qlcg_life_need_rate(double gain);
int qlcg_life_need_phase(int64_t minute,int rate);
int qlcg_life_need_delta(int64_t minute,int64_t minutes,int rate);
int qlcg_life_breakfast_start(const QlcgDollPersonalityProfile *p);
int qlcg_life_snack_start(int bed,bool wild);
bool qlcg_life_ration_due(const QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,LifeTime time,bool available);
void qlcg_life_serve_ration(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,int32_t day);
uint8_t qlcg_life_claim_self_meal(QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,
                               LifeTime time,bool reserve_ration,bool wild);
int qlcg_life_self_meal_duration(const QlcgDollPersonalityProfile *p,uint8_t slot);
bool qlcg_life_eat_carried_meal(QlcgDollLifeResident *r,uint8_t slot);
void qlcg_life_eat_home_meal(QlcgDollLifeResident *r,uint8_t slot);
bool qlcg_life_assigned_home(const QlcgDollLifeResident *r);
void qlcg_life_coarse_self_meal(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,const QlcgDollPersonalityProfile *p,
                             LifeTime time,bool ration);
void qlcg_life_start_task(QlcgDollLifeResident *r,QlcgDollLifeTask task,QlcgDollLifeReason reason,
                       QlcgDollLifeTarget target,int64_t until);
void qlcg_life_home_door(const LifeLayout *layout,int home,float *x,float *z);
void qlcg_life_exit_home(const LifeLayout *layout,QlcgDollLifeResident *r);
bool qlcg_life_walk_to(const LifeLayout *layout,QlcgDollLifeResident *r,float x,float z,float yaw);
bool qlcg_life_nav_steer(const QlcgCampNavCache *nav,const QlcgDollWatchContext *base_obs,bool query_nav,
                         float radius,const QlcgDollLifeResident *r,float fallback_x,float fallback_z,
                         float *wx_out,float *wz_out,float *nx_out,float *nz_out);
float qlcg_life_resident_move_speed(const MacroWorld *w,double x,double z,QlcgDollLifeResident *r,float base_speed);
const QlcgAffordance *qlcg_life_resident_work(const QlcgCampNavCache *nav,const QlcgDollLifeResident *r);
bool qlcg_life_resident_has_room(const LifeLayout *layout,const QlcgDollLifeResident *r);
bool qlcg_life_sample_daily_routine(const QlcgDollCamp *layout,QlcgDollLifeResident *r,int role,LifeTime time,
                                 bool guard,QlcgDollSample *sample);
void qlcg_life_act_routine(const LifeLayout *layout,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                        const QlcgDollSample *sample,LifeTime time,bool guard);
bool qlcg_life_tea_possible(const QlcgDollLifeResident *r,LifeTime time);
void qlcg_life_finish_tea(MacroWorld *w,QlcgDollLifeCamp *camp,const TerritoryFaction *f,
                       QlcgDollLifeResident *r,QlcgDollLifeResident *mate,LifeTime time);
void qlcg_life_distant_care(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,int64_t elapsed,
                          uint32_t mask,const LifeLayout *prepared);
void qlcg_life_advance_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                             QlcgDollLifeResident *r,LifeTime time,bool ration);
void qlcg_life_materialize_camp_residents(QlcgCampNavCache *nav,QlcgDollLifeCamp *camp,LifeTime time,uint32_t mask);
void qlcg_life_step_t0_camp(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                         const QlcgDollViewScope *scope,float dt,uint32_t mask);
void qlcg_life_update_wild_worlds(MacroWorld *world,const QlcgWildView *view,QlcgWildActive *active);
bool qlcg_life_index_resident(MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,bool add);

/* 分级调度 */
void qlcg_life_update_tiers(MacroWorld *w,double unix_ms,double dt,int cx,int cz,const QlcgDollViewScope *scope);

/* 营地政策 */
int qlcg_life_prayer_altar_slot(const LifeLayout *layout);
void qlcg_life_guard_schedule(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time);
bool qlcg_life_local_position(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r,float *x,float *z);
bool qlcg_life_owns_position(const MacroWorld *w,const TerritoryFaction *f,float x,float z);
void qlcg_life_priest_step(MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                       QlcgDollLifeResident *priest,LifeTime time);
bool qlcg_life_coarse_prayer_body(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r);
int qlcg_life_prayer_batch_start(const QlcgDollLifeResident *r);
bool qlcg_life_sample_coarse_prayer(const MacroWorld *w,const TerritoryFaction *f,const LifeLayout *layout,
                                 QlcgDollLifeResident *r,LifeTime time);
void qlcg_life_finish_prayer(QlcgDollLifeResident *r,int32_t day);
void qlcg_life_leave_prayer(const LifeLayout *layout,QlcgDollLifeResident *r);
bool qlcg_life_morning_prayer(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                           const LifeLayout *layout,QlcgDollLifeResident *r,LifeTime time,bool ration);
void qlcg_life_find_enclosures(MacroWorld *w,const QlcgDollViewScope *scope,struct QlcgDollLife *state,
                            bool classified,double deadline);
void qlcg_life_leave_enclosure(QlcgDollLifeResident *r);
bool qlcg_life_enclosure_step(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                           const QlcgDollViewScope *scope,QlcgDollLifeResident *r,LifeTime time,bool ration);

/* 生命周期 */
QlcgDollLifeResident *qlcg_life_choose_heir(const MacroWorld *w,QlcgDollLifeCamp *camp,
                                       QlcgDollFamilyRef parent,uint32_t leader,const double *durability);
void qlcg_life_elect_leader(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeResident *best);
void qlcg_life_age_camp_span(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,
                          double start,bool losses_possible);
void qlcg_life_age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t from,int64_t elapsed,double start);
const MacroWorld *qlcg_life_encounter_position(const MacroWorld *home,int faction,const QlcgDollLifeResident *r,
                                               float *x,float *z);
void qlcg_life_tier_encounter(MacroWorld *root,QlcgDollRef ref,QlcgDollLifeResident *r,int64_t minute);
void qlcg_life_tier_age_camp(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,uint32_t mask,int64_t minute,
                         bool visible_meals);
void qlcg_life_tier_age_independents(MacroWorld *w,int64_t minute,int band,int first,int last,double deadline,
                                  QlcgDollLifeStats *stats);
typedef struct { const MacroWorld *world; int cell; int32_t day; float value; } LifeTemperature;
bool qlcg_life_tier_advance_person(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                   QlcgDollLifeResident *r,int64_t to,QlcgDollLifeResident **arrivals,
                                   LifeTemperature *cached,bool visible_meals);
uint32_t qlcg_life_tier_tea_boundary(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                                     uint32_t mask,int64_t *end);
void qlcg_life_tier_finish_tea(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,
                               uint32_t scheduled,LifeTime time);

#endif
