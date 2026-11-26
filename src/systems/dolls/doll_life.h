#ifndef QLCG_DOLL_LIFE_H
#define QLCG_DOLL_LIFE_H

#include "doll_sim.h"
#include "doll_combat.h"
#include "../world/cave_sites.h"

struct QlcgCampNavCache;
struct RegionData;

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
} QlcgDollViewScope;

enum { QLCG_LIFE_RESIDENTS=QLCG_CIV_POP_MAX, QLCG_LIFE_NEED_MAX=1000, QLCG_DOLL_NAME_BYTES=161,
       QLCG_DOLL_FULL_NAME_BYTES=QLCG_DOLL_NAME_BYTES, QLCG_DOLL_YEAR_DAYS=365, QLCG_DOLL_ADULT_YEARS=18,
       QLCG_DOLL_CONCEPTION_MIN_DAYS=4000, QLCG_DOLL_CONCEPTION_MAX_DAYS=20000,
       QLCG_DOLL_GESTATION_DAYS=280, QLCG_DOLL_GESTATION_MINUTES=QLCG_DOLL_GESTATION_DAYS*1440 };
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

typedef struct QlcgDollLifeResident {
    uint32_t id,partner_id;
    float x,z,yaw;
    int64_t until_minute;
    int32_t meal_day,tea_day;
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
    uint8_t routine_state,moving,indoor,work_plot;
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
    float door_blend, nav_x[8], nav_z[8];
    float walk_x,walk_z,walk_yaw;
    float wild_goal_x,wild_goal_z,forage_progress;
    struct QlcgDollLifeResident *next_independent;
} QlcgDollLifeResident;

typedef struct {
    int32_t day,food,wood,fiber;
    bool pending;
} QlcgDollLifeHarvest;

enum { CARAVAN_OUTBOUND, CARAVAN_CAMPED, CARAVAN_JOIN, CARAVAN_HOME };
enum { CARAVAN_ROUTE_MAX=8, CARAVAN_STEP_MINUTES=30 };
enum { CARAVAN_TUNNEL=4 };
typedef struct {
    uint32_t members;
    uint32_t leader_id,seed;
    int32_t cx,cz,goal_x,goal_z,food;
    int64_t next_minute;
    char destination[17];
    uint8_t phase,length,cursor,tent_style,directions[CARAVAN_ROUTE_MAX];
    QlcgTunnelShortcut tunnels[CARAVAN_ROUTE_MAX];
    int32_t energy,copper_ore,iron_ore;
    int32_t energy_day;
    bool heated, mined, flag_issued;
    uint8_t cave_mode;
    int32_t cave_cx,cave_cz;
    QlcgCaveVisit cave_visit;
    int64_t cave_minute;
    int64_t cave_until;
    float cave_distance;
    int64_t cave_search_minute;
    /* 以下仅用于本次运行的地表校验和步态插值。 */
    uint32_t checked_surface,checked_delta;
    uint32_t cave_surface,cave_delta,tunnel_ore_revision;
    int32_t tunnel_cx,tunnel_cz;
    QlcgTunnelShortcut tunnel_edge;
    QlcgCaveVisit tunnel_path;
    bool storm;
    int64_t pose_minute;
} QlcgCaravan;

typedef struct QlcgDollLifeCamp {
    char faction_uid[17];
    int32_t faction_id,guard_day;
    int64_t last_minute;
    double last_move_ms;
    bool lot_furnishings; /* 最后编辑地块撤销时刷新默认值 */
    bool chair_named,chair_generated;
    uint32_t chair_owner,guard_owner,revision,meals,teas,shifts,harvests;
    uint32_t active_slots,reclaim_slots;
    uint8_t tier;
    float chair_x,chair_z,chair_yaw;
    QlcgDollLifeHarvest crops[QLCG_CIV_FARMS];
    int64_t cave_weather_minute,cave_search_minute;
    bool cave_storm,cave_weather_ready;
    QlcgCaveVisit cave_candidate;
    QlcgCaravan caravan;
    struct QlcgCampNavCache *nav;
    QlcgDollLifeResident residents[QLCG_LIFE_RESIDENTS];
} QlcgDollLifeCamp;

typedef struct {
    double update_ms;
    int camps[3],deferred;
} QlcgDollLifeStats;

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
QlcgDollLifeCamp *qlcg_doll_roster(MacroWorld *world,int faction,double unix_ms);
QlcgDollLifeResident *qlcg_doll_member(MacroWorld *world,int faction,uint32_t id);
QlcgDollLifeResident *qlcg_doll_new_body(MacroWorld *world,int faction,const char *name,double unix_ms);
void qlcg_doll_life_sync_population(MacroWorld *world,int faction);
QlcgDollLifeResident *qlcg_doll_resolve(const MacroWorld *root,QlcgDollRef ref,MacroWorld **home,int *faction);
int qlcg_doll_strike(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,int power,bool edged,
                     uint32_t roll,double unix_ms);
int qlcg_doll_strike_item(MacroWorld *world,QlcgDollRef target,QlcgDollHitPart part,InventoryItem weapon,
                          int power,uint32_t roll,double unix_ms);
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
bool qlcg_doll_life_set_identity(MacroWorld *world,int faction_id,uint32_t resident_id,
                                 const char *clan_name,const char *name);
bool qlcg_doll_life_swap_inventory(MacroWorld *world,int faction_id,uint32_t resident_id,Inventory *inventory);
int qlcg_doll_life_reclaim_count(const MacroWorld *w,const TerritoryFaction *f);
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
