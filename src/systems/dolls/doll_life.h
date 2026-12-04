#ifndef QLCG_DOLL_LIFE_H
#define QLCG_DOLL_LIFE_H

#include "doll_sim.h"
#include "../world/world_road.h"
#include "doll_combat.h"
#include "doll_personality.h"
#include "doll_reputation.h"
#include "../world/cave_sites.h"

struct QlcgCampNavCache;
struct RegionData;

typedef enum {
    DOLL_TIER_T0, DOLL_TIER_T1, DOLL_TIER_T2, DOLL_TIER_T3, DOLL_TIER_T4,
    DOLL_TIER_T5, DOLL_TIER_T6, DOLL_TIER_T7, DOLL_TIER_T8, DOLL_TIER_T9, DOLL_TIER_COUNT
} QlcgDollTier;
typedef enum {
    DOLL_CONTACT_DIALOGUE, DOLL_CONTACT_TRADE, DOLL_CONTACT_GIFT, DOLL_CONTACT_TEA,
    DOLL_CONTACT_COMBAT, DOLL_CONTACT_POSSESSION, DOLL_CONTACT_FOLLOW
} QlcgDollContact;

typedef enum { DOLL_PIPE_T0=0, DOLL_PIPE_T1=1, DOLL_PIPE_T2=2, DOLL_PIPE_T3=3 } QlcgDollPipeTier;
typedef enum {
    DOLL_WILD_NONE=0, DOLL_WILD_RETURN=1, DOLL_WILD_ROAM=2,
    DOLL_WILD_FORAGE=3, DOLL_WILD_SHELTER=4, DOLL_WILD_REST=5
} QlcgDollWildMode;

typedef struct QlcgDollViewScope {
    bool active;
    float cam_x, cam_z, cam_yaw, view_radius_m, standby_radius_m, mid_radius_m;
    float frustum[6][4], frustum_ox, frustum_oz;
    bool has_frustum;
    const struct RegionData *region;
    bool tiered,atlas,atlas_detail;
    uint64_t view_revision;
    float velocity_x,velocity_z;
    QlcgDollRef aim,interaction,combat_target;
    bool (*atlas_contains)(const void *context,const MacroWorld *world,double wx,double wz);
    const void *atlas_context;
} QlcgDollViewScope;

enum { QLCG_LIFE_RESIDENTS=QLCG_CIV_POP_MAX, QLCG_LIFE_NEED_MAX=1000, QLCG_DOLL_NAME_BYTES=161,
       QLCG_DOLL_FULL_NAME_BYTES=QLCG_DOLL_NAME_BYTES, QLCG_DOLL_YEAR_DAYS=365, QLCG_DOLL_ADULT_YEARS=18,
       QLCG_DOLL_CONCEPTION_MIN_DAYS=4000, QLCG_DOLL_CONCEPTION_MAX_DAYS=20000,
       QLCG_DOLL_GESTATION_DAYS=280, QLCG_DOLL_GESTATION_MINUTES=QLCG_DOLL_GESTATION_DAYS*1440 };
enum { DOLL_SELF_BREAKFAST=1,DOLL_SELF_LUNCH=2,DOLL_SELF_DINNER=4,DOLL_SELF_SNACK=8,DOLL_SELF_MEALS=15 };
#define QLCG_LIFE_TEA_TABLE_M .72f
#define QLCG_LIFE_TEA_COMPANION_M 1.55f
typedef enum { DOLL_LIFE_NEAR,DOLL_LIFE_MID,DOLL_LIFE_DORMANT } QlcgDollLifeTier;
enum { DOLL_CAVE_NONE, DOLL_CAVE_SHELTER, DOLL_CAVE_MINE, DOLL_CAVE_EXIT, DOLL_CAVE_TRAVEL, DOLL_CAVE_EXIT_TO_MINE };
typedef enum {
    DOLL_LIFE_ROUTINE,DOLL_LIFE_REST,DOLL_LIFE_MEAL,DOLL_LIFE_TEA,DOLL_LIFE_HARVEST,DOLL_LIFE_SHIFT,
    DOLL_LIFE_RECOVER,DOLL_LIFE_MINISTER,
    DOLL_LIFE_TASK_COUNT
} QlcgDollLifeTask;
typedef enum {
    DOLL_LIFE_SCHEDULE,DOLL_LIFE_TIRED,DOLL_LIFE_HUNGRY,DOLL_LIFE_LONELY,DOLL_LIFE_CROP_READY,DOLL_LIFE_COVER,
    DOLL_LIFE_LOW_CONDITION,DOLL_LIFE_LOW_WILL,
    DOLL_LIFE_REASON_COUNT
} QlcgDollLifeReason;
typedef enum {
    DOLL_LIFE_NO_TARGET,DOLL_LIFE_HOME,DOLL_LIFE_HEARTH,DOLL_LIFE_CHAIR,DOLL_LIFE_FIELD,DOLL_LIFE_WATCH_POST,
    DOLL_LIFE_TEA_TABLE,DOLL_LIFE_GRANARY,DOLL_LIFE_ALTAR,DOLL_LIFE_RESIDENT,
    DOLL_LIFE_TARGET_COUNT
} QlcgDollLifeTarget;

typedef struct {
    uint64_t serial;
    int32_t plane_x,plane_z;
    char name[QLCG_DOLL_NAME_BYTES];
} QlcgDollClan;

typedef struct {
    uint32_t id;
    int32_t plane_x,plane_z;
} QlcgDollFamilyRef;

typedef struct {
    int64_t until_minute;
    int32_t day,blocked_day;
    uint8_t place;
    bool completed,arrived,blocked,sampled;
} QlcgDollPrayer;

typedef struct QlcgDollLifeResident {
    uint32_t id,partner_id;
    float x,z,yaw;
    int64_t until_minute, last_sim_minute, battle_next_minute;
    QlcgDollRef battle_opponent;
    QlcgDollRef enclosure_target;
    uint8_t enclosure_side;
    QlcgDollPrayer prayer;
    int32_t last_contact_day;
    uint64_t contact_order;
    bool sim_ready, physiology_rest, following_player, blocks_player, player_combat, pending_visibility, needs_placement;
    uint8_t sim_tier, movement_tier, space_ring, pending_tier;
    bool tier_ready;
    double demote_at, decision_at, motion_at;
    int32_t meal_day,tea_day;
    int32_t self_meal_day;
    uint8_t self_meals,self_meal;
    uint16_t will,satiety,energy,social,closeness;
    uint16_t altar_minutes;
    bool altar_full_will;
    uint32_t aid_target;
    double durability,max_days;
    float temperature,height;
    bool placed,active_motion,company;
    int32_t plane_x,plane_z;
    float wx,wz,eye_y;
    uint8_t slot,role,home,task,resume_task,reason,target;
    uint8_t routine_state,routine_motion,moving,indoor,work_plot;
    char name[QLCG_DOLL_NAME_BYTES];
    Inventory inventory;
    bool controlled,travelled;
    QlcgDollClan clan;
    bool can_gestate,can_impregnate,miscarried;
    int32_t gestation_minutes;
    uint32_t family_id;
    QlcgDollFamilyRef gestation_parent;
    double age_days,miscarriage_loss;
    uint16_t will_shock;
    QlcgDollCombat combat;
    int32_t last_mine_day;
    bool mined, cave_feet;
    float cave_y;
    QlcgCaveVisit cave_visit;
    float cave_distance;
    int64_t cave_until;
    uint8_t cave_mode;
    bool cave_entered;
    uint32_t cave_surface,cave_delta;
    CavePoint cave_step;
    bool home_bound, walk_arrived;
    int32_t home_cx, home_cz, wild_unseen_minutes;
    uint16_t home_part;
    uint8_t pipe_tier, wild_mode, nav_count, nav_index;
    int seat_slot, home_slot;
    int work_lease;
    uint8_t work_approach;
    QlcgDollWorkPose work;
    float door_blend, nav_x[8], nav_z[8];
    float walk_x,walk_z,walk_yaw;
    float wild_goal_x,wild_goal_z,forage_progress,wild_walk_m;
    QlcgDollPersonality personality;
    QlcgDollPersonalityCache personality_cache;
    QlcgDollReputation reputation;
    int64_t social_check_minute;
    char affiliation[17]; /* 聚落收容的独立人偶链 */
    struct QlcgDollLifeResident *next_independent;
} QlcgDollLifeResident;

static inline QlcgDollPersonality qlcg_doll_resident_personality(const QlcgDollLifeResident *r) {
    return r->personality.assigned?r->personality:qlcg_doll_personality_from_id(r->id);
}

static inline const QlcgDollPersonalityProfile *qlcg_doll_resident_profile(QlcgDollLifeResident *r) {
    return qlcg_doll_personality_profile(r->id,r->personality,&r->personality_cache);
}

typedef struct {
    int32_t day,food,wood,fiber;
    bool pending;
} QlcgDollLifeHarvest;

enum { CARAVAN_OUTBOUND, CARAVAN_CAMPED, CARAVAN_JOIN, CARAVAN_HOME };
enum { CARAVAN_ROUTE_MAX=8, CARAVAN_STEP_MINUTES=30 };
enum { CARAVAN_TUNNEL=4, CARAVAN_ROAD=5 };
typedef struct {
    uint32_t members;
    uint32_t leader_id,seed;
    int32_t cx,cz,goal_x,goal_z,food;
    int64_t next_minute;
    char destination[17];
    uint8_t phase,length,cursor,tent_style,directions[CARAVAN_ROUTE_MAX];
    QlcgTunnelShortcut tunnels[CARAVAN_ROUTE_MAX];
    RoadLeg roads[CARAVAN_ROUTE_MAX];
    int road_minutes,road_camp_step;
    bool wagon;
    /* 扎营后待恢复的行程阶段 */
    uint8_t resume_phase,travel_steps;
    bool packed_flag;
    float flag_x,flag_z;
    int32_t center_paid;
    double center_complete_day;
    int home_faction; /* 由所属名册重建。 */
    int32_t energy,copper_ore,iron_ore;
    int32_t energy_day;
    bool heated, mined;
    uint8_t cave_mode;
    int32_t cave_cx,cave_cz;
    QlcgCaveVisit cave_visit;
    int64_t cave_minute;
    int64_t cave_until;
    float cave_distance;
    int64_t cave_search_minute;
    /* 以下仅用于本次运行的地表校验和步态插值。 */
    uint32_t checked_surface,checked_delta,checked_territory,checked_claim,checked_farms;
    uint32_t cave_surface,cave_delta,tunnel_ore_revision;
    int32_t tunnel_cx,tunnel_cz;
    QlcgTunnelShortcut tunnel_edge;
    QlcgCaveVisit tunnel_path;
    bool storm;
    int64_t pose_minute,checked_minute;
} QlcgCaravan;

enum { DOLL_AGE_BANDS=6, DOLL_HEALTH_BANDS=4 };
typedef struct { uint8_t age,job,pregnant,health,count; } QlcgDollPopulationBucket;

typedef struct QlcgDollLifeCamp {
    char faction_uid[17];
    int32_t faction_id,guard_day;
    int64_t last_minute;
    double last_move_ms;
    bool lot_furnishings; /* 最后编辑地块撤销时刷新默认值 */
    bool chair_named,chair_generated;
    uint32_t chair_owner,guard_owner,revision,meals,teas,shifts,harvests;
    uint32_t active_slots,reclaim_slots;
    uint8_t bucket_count;
    int32_t bucket_day;
    QlcgDollPopulationBucket buckets[QLCG_LIFE_RESIDENTS];
    uint8_t tier;
    float chair_x,chair_z,chair_yaw;
    QlcgDollLifeHarvest crops[QLCG_CIV_FARMS];
    int64_t cave_weather_minute,cave_search_minute;
    bool cave_storm,cave_weather_ready;
    QlcgCaveVisit cave_candidate;
    QlcgCaravan caravan;
    uint32_t army_members; /* 由已存档出征队伍重建 */
    struct QlcgCampNavCache *nav;
    QlcgDollLifeResident residents[QLCG_LIFE_RESIDENTS];
} QlcgDollLifeCamp;

static inline uint32_t qlcg_doll_away(const QlcgDollLifeCamp *camp) {
    return camp->caravan.members|camp->army_members;
}

typedef struct {
    double update_ms;
    int camps[3],deferred,tiers[DOLL_TIER_COUNT],deferred_tiers[DOLL_TIER_COUNT];
    double budget_ms[4];
    bool over_budget;
} QlcgDollLifeStats;

int32_t qlcg_doll_game_day(int64_t minute);
int64_t qlcg_doll_contact_age(const QlcgDollLifeResident *resident,int32_t today);
bool qlcg_doll_record_contact(const MacroWorld *root,QlcgDollRef ref,double unix_ms,QlcgDollContact contact);
bool qlcg_doll_set_following(const MacroWorld *root,QlcgDollRef ref,bool following,double unix_ms);
void qlcg_doll_battle_advance(MacroWorld *w,QlcgDollRef fighter,int64_t minute);
void qlcg_doll_life_step(MacroWorld *w,double unix_ms,bool flush);
QlcgDollLifeResident *qlcg_doll_transfer_resident(MacroWorld *w,int from,int slot,int to,
                                                 QlcgDollLifeResident *reserve,bool outside);
void qlcg_doll_rekey_camp(MacroWorld *w,int faction,QlcgDollLifeCamp *camp,const char *old_uid);
bool qlcg_doll_join_expedition_host(MacroWorld *w,QlcgDollLifeResident *resident,int faction);
bool qlcg_doll_battle_begin(MacroWorld *world,QlcgDollRef first,QlcgDollRef second,double unix_ms);
bool qlcg_doll_battle_goal(const MacroWorld *world,const QlcgDollLifeResident *r,float *x,float *z);
uint32_t qlcg_doll_heir(const MacroWorld *home,const TerritoryFaction *f,const QlcgDollLifeCamp *camp);
double qlcg_doll_lifespan(uint32_t seed);
double qlcg_doll_wear(const QlcgDollLifeResident *r);
void qlcg_doll_roll_fertility(QlcgDollLifeResident *r);
void qlcg_doll_init_adult(QlcgDollLifeResident *r);
bool qlcg_doll_adult(const QlcgDollLifeResident *r);
bool qlcg_doll_in_danger(const QlcgDollLifeResident *r);
enum { DOLL_GRADE_LOW=2,DOLL_GRADE_NORMAL=4,DOLL_GRADE_GOOD=5,
       DOLL_ALTAR_GRADE_MINUTES=60,DOLL_ALTAR_MINUTES_MAX=DOLL_GRADE_GOOD*DOLL_ALTAR_GRADE_MINUTES,
       DOLL_PRIEST_SCAN_M=16,DOLL_PRIEST_REACH_M=2,DOLL_PRIEST_AID_END=910 };
bool qlcg_doll_work_blocked(const QlcgDollLifeResident *r);
QlcgDollBody qlcg_doll_body(const QlcgDollLifeResident *r,const QlcgDollType *type);
bool qlcg_doll_can_conceive(const QlcgDollLifeResident *mother,const QlcgDollLifeResident *other);
bool qlcg_doll_conceive(const MacroWorld *root,QlcgDollRef mother_ref,QlcgDollRef other_ref);
bool qlcg_doll_named(const QlcgDollLifeResident *r);
void qlcg_doll_display_name(const QlcgDollLifeResident *r,char *out,size_t size);
bool qlcg_doll_same_clan(const QlcgDollClan *a,const QlcgDollClan *b);
bool qlcg_doll_found_clan(MacroWorld *w,QlcgDollClan *out,const char *name);
const char *qlcg_doll_condition(double percent);
const char *qlcg_doll_temperature(float temperature);
float qlcg_doll_clothing_warmth(const Inventory *inv);
uint16_t qlcg_doll_food_satiety(InventoryItem item);
int qlcg_doll_will_target(const QlcgDollLifeResident *r);
bool qlcg_doll_eat_item(MacroWorld *world,QlcgDollLifeResident *r,InventoryPosition position);
bool qlcg_doll_auto_eat(MacroWorld *world,QlcgDollLifeResident *r,bool require_flag);
double qlcg_doll_settled_time(const MacroWorld *world,double unix_ms);
void qlcg_doll_life_clock(MacroWorld *world,double unix_ms);
void qlcg_doll_life_prepare_frame(MacroWorld *world);
void qlcg_doll_life_calendar(MacroWorld *world,double unix_ms);
QlcgDollLifeCamp *qlcg_doll_roster(MacroWorld *world,int faction,double unix_ms);
QlcgDollLifeResident *qlcg_doll_member(MacroWorld *world,int faction,uint32_t id);
const QlcgDollType *qlcg_doll_resident_type(const MacroWorld *world,const TerritoryFaction *faction,
                                           const QlcgDollLifeResident *resident);
QlcgDollLifeResident *qlcg_doll_new_body(MacroWorld *world,int faction,const char *name,double unix_ms);
void qlcg_doll_life_sync_population(MacroWorld *world,int faction);
bool qlcg_doll_bucket_starve(MacroWorld *world,TerritoryFaction *f);

QlcgDollLifeResident *qlcg_doll_resolve(const MacroWorld *root,QlcgDollRef ref,MacroWorld **home,int *faction);
int qlcg_doll_strike(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,int power,bool edged,
                     uint32_t roll,double unix_ms);
int qlcg_doll_strike_item(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,InventoryItem weapon,
                          int power,uint32_t roll,double unix_ms);
int qlcg_doll_strike_from(MacroWorld *world,QlcgDollRef actor,QlcgDollRef target,QlcgDollHitPart part,
                         InventoryItem weapon,int power,uint32_t roll,double unix_ms);
bool qlcg_doll_ref_equal(const QlcgDollRef *a,const QlcgDollRef *b);
QlcgDollRef qlcg_doll_ref(const MacroWorld *home,int faction,uint32_t id);
bool qlcg_doll_index(MacroWorld *place,QlcgDollRef ref,bool add);
void qlcg_doll_unplace(MacroWorld *home,const TerritoryFaction *faction,QlcgDollLifeResident *r);
bool qlcg_doll_reindex(MacroWorld *root);
void qlcg_doll_repair_links(QlcgDollLifeCamp *camp);
void qlcg_doll_life_update(MacroWorld *world,double unix_ms,double real_dt,int player_cx,int player_cz);
void qlcg_doll_life_update_view(MacroWorld *world,double unix_ms,double real_dt,int player_cx,int player_cz,
                                const QlcgDollViewScope *scope);
void qlcg_doll_retire_slot(MacroWorld *world,const TerritoryFaction *faction,QlcgDollLifeCamp *camp,int slot);
void qlcg_doll_life_drop_camp(MacroWorld *world,int faction);
void qlcg_doll_life_jump(MacroWorld *world,double unix_ms);
void qlcg_doll_life_free(MacroWorld *world);
const QlcgDollLifeCamp *qlcg_doll_life_camp(const MacroWorld *world,const TerritoryFaction *faction);
const QlcgDollLifeCamp *qlcg_doll_life_camp_at(const MacroWorld *world,int faction_id);
const QlcgDollLifeResident *qlcg_doll_life_find(const MacroWorld *world,const TerritoryFaction *faction,uint32_t id);
const QlcgDollLifeResident *qlcg_doll_life_ensure_resident(MacroWorld *world,const TerritoryFaction *faction,
                                                         uint32_t id,double unix_ms);
const Inventory *qlcg_doll_life_inventory(const MacroWorld *world,int faction_id,uint32_t resident_id);
bool qlcg_doll_life_set_name(MacroWorld *world,int faction_id,uint32_t resident_id,const char *name);
bool qlcg_doll_can_assign_home(const MacroWorld *world,const TerritoryFaction *faction);
bool qlcg_doll_assign_home(MacroWorld *world,const TerritoryFaction *faction,uint32_t resident_id,
                           int cx,int cz,uint16_t part);
bool qlcg_doll_life_set_identity(MacroWorld *world,int faction_id,uint32_t resident_id,
                                 const char *clan_name,const char *name);
bool qlcg_doll_life_swap_inventory(MacroWorld *world,int faction_id,uint32_t resident_id,Inventory *inventory);
int qlcg_doll_life_reclaim_count(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_doll_life_identity_retained(const MacroWorld *world,const TerritoryFaction *faction,const QlcgDollLifeResident *resident);
bool qlcg_doll_life_resident_retained(const MacroWorld *world,const TerritoryFaction *faction,const QlcgDollLifeResident *resident);
bool qlcg_doll_life_give(MacroWorld *world,int faction_id,uint32_t resident_id,Inventory *inventory,InventoryPosition position);
bool qlcg_doll_assign_job(MacroWorld *w,int faction,uint32_t id,int role);
bool qlcg_doll_appoint_priest(MacroWorld *w,TerritoryFaction *f,double unix_ms);
bool qlcg_doll_life_set_controlled(MacroWorld *world,int faction_id,uint32_t resident_id,bool controlled);
bool qlcg_doll_life_set_pose(MacroWorld *world,int faction_id,uint32_t resident_id,float x,float z,float yaw);
void qlcg_doll_life_seed_residents(const MacroWorld *world,const TerritoryFaction *faction,QlcgDollLifeCamp *camp);
bool qlcg_doll_life_attach(MacroWorld *world,const QlcgDollLifeCamp *camp);
QlcgDollLifeStats qlcg_doll_life_stats(const MacroWorld *world);
bool qlcg_doll_life_sample(const QlcgDollCamp *layout,const QlcgDollLifeResident *resident,double unix_ms,
                           int utc_offset,QlcgDollSample *out);
bool qlcg_doll_life_offer_harvest(MacroWorld *world,const TerritoryFaction *faction,int plot,int day,
                                  int food,int wood,int fiber);

#endif
