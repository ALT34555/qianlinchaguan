#ifndef QLCG_DOLL_AFFORDANCE_H
#define QLCG_DOLL_AFFORDANCE_H

#include "doll_watch.h"
#include "systems/world/planet_macro.h"

struct QlcgDollLifeCamp;
struct QlcgDollLifeResident;
struct QlcgNavRouteStep;

typedef enum {
    AFF_RABBIT_HOLE = 0,
    AFF_SEAT_SOCKET = 1,
    AFF_SEAT_FREE = 2,
    AFF_HEARTH = 3,
    AFF_FIELD_WORK = 4,
    AFF_WORKSITE = 5,
    AFF_ALTAR = 6,
    AFF_WATCH_POST = 7,
    AFF_GRANARY = 8,
    AFF_WORKBENCH = 9,
    AFF_WORK_ENTRY = 10
} QlcgAffordanceKind;

typedef enum {
    AFF_PERM_ALL = 0,
    AFF_PERM_NAMED_ONLY = 1
} QlcgAffordancePerm;

enum { QLCG_ALTAR_CAPACITY=2, QLCG_CUSTOM_HOME_PART=4095 };

typedef struct {
    uint8_t kind, perm, capacity, used;
    int32_t cx, cz;
    uint16_t part_idx;
    bool sealed_entrance;
    union { int work_door,home_part_idx; };
    float x, z, entry_x, entry_z, yaw;
    float work_dx,work_height,work_dz,work_foot_y;
    union {
        struct { float work_base_dx,work_base_dz; };
        struct { float home_x,home_z; };
        int custom_home_chunk;
    };
    bool work_has_foot_y,work_terrain_target,work_has_model_base,work_flat_model_base;
    uint32_t usage_epoch,owners[4];
} QlcgAffordance;

typedef struct {
    int32_t cx, cz;
    float x,z,half_x,half_z,yaw,cos_yaw,sin_yaw;
} QlcgNavObstacle;

typedef struct {
    int32_t to_chunk;
    float x,z,step_cost;
} QlcgNavPortal;

typedef struct {
    int32_t cx, cz;
    int slot_start, slot_count;
    int custom_home_slot;
    int obs_start, obs_count;
    int portal_start, portal_count;
    float center_x, center_z;
    float obs_extent_x,obs_extent_z;
} QlcgNavChunk;

typedef struct QlcgCampNavCache {
    int32_t faction_id;
    uint32_t territory_revision,farms_revision,construction_revision,surface_revision;
    uint32_t lot_signature,work_signature,usage_epoch;
    float flag_x,flag_z,chair_x,chair_z,chair_yaw;
    bool flag_claimed,chair_generated,build_failed;
    QlcgAffordance *slots;
    int slot_count, slot_cap, altar_slot, workbench_count,home_count;
    int planter_season;
    QlcgNavObstacle *obstacles;
    int obs_count, obs_cap;
    QlcgNavChunk *chunks;
    int chunk_count, chunk_cap;
    QlcgNavPortal *portals;
    int portal_count, portal_cap;
    struct QlcgNavRouteStep *route_steps;
} QlcgCampNavCache;

typedef struct { int32_t cx,cz; uint16_t part; } QlcgCampHome;

float qlcg_camp_wrap_dx(const MacroWorld *w, float dx);
void qlcg_camp_nav_free(QlcgCampNavCache *nav);
QlcgCampNavCache *qlcg_camp_nav_sync(const MacroWorld *w, const TerritoryFaction *f,
                                     struct QlcgDollLifeCamp *camp);
int qlcg_camp_nav_find_chunk(const QlcgCampNavCache *nav, int cx, int cz);
void qlcg_camp_nav_clear_usage(QlcgCampNavCache *nav);
bool qlcg_camp_nav_mark_used(QlcgCampNavCache *nav, int slot_idx, uint32_t owner_id);
void qlcg_camp_nav_release_slot(QlcgCampNavCache *nav,int slot_idx,uint32_t owner_id);
int qlcg_camp_seat_at(const QlcgCampNavCache *nav,float x,float z,float radius);
int qlcg_camp_workbench_at(const QlcgCampNavCache *nav,float x,float z,float radius);
int qlcg_camp_find_field_work(const QlcgCampNavCache *nav,int plot,float x,float z,uint32_t self_id);
int qlcg_camp_find_slot(const QlcgCampNavCache *nav, QlcgAffordanceKind kind, bool named,
                        float from_x, float from_z, uint32_t self_id,
                        float avoid_x, float avoid_z);
int qlcg_camp_find_seat(const QlcgCampNavCache *nav, bool named,
                        float from_x, float from_z, uint32_t self_id);
QlcgCampHome qlcg_camp_home_address(const QlcgCampNavCache *nav,int slot);
int qlcg_camp_home_at(const QlcgCampNavCache *nav,QlcgCampHome home);
void qlcg_camp_bind_home(const QlcgCampNavCache *nav,int slot,struct QlcgDollLifeResident *resident);
int qlcg_camp_resolve_home(const QlcgCampNavCache *nav, const struct QlcgDollLifeCamp *camp,
                           struct QlcgDollLifeResident *r);
int qlcg_camp_nav_route(QlcgCampNavCache *nav, float sx, float sz,
                        float gx, float gz, float out_x[], float out_z[], int max_pts);
int qlcg_camp_nav_obstacles_near(const QlcgCampNavCache *nav, float x, float z,
                                 float radius, QlcgWatchObstacle *out, int cap);
bool qlcg_camp_seat_occupied(const MacroWorld *w, const TerritoryFaction *f,
                             float camp_rel_x, float camp_rel_z);

#endif
