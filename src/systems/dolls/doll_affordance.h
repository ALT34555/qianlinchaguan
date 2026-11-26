#ifndef QLCG_DOLL_AFFORDANCE_H
#define QLCG_DOLL_AFFORDANCE_H

#include "doll_watch.h"
#include "../world/planet_macro.h"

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
    AFF_GRANARY = 8
} QlcgAffordanceKind;

typedef enum {
    AFF_PERM_ALL = 0,
    AFF_PERM_NAMED_ONLY = 1
} QlcgAffordancePerm;

typedef struct {
    uint8_t kind, perm, capacity, used;
    int32_t cx, cz;
    uint16_t part_idx;
    float x, z, entry_x, entry_z, yaw;
    uint32_t usage_epoch,owners[4];
} QlcgAffordance;

typedef struct {
    int32_t cx, cz;
    float x, z, half_x, half_z;
} QlcgNavObstacle;

typedef struct {
    int32_t to_chunk;
    float x, z;
} QlcgNavPortal;

typedef struct {
    int32_t cx, cz;
    int slot_start, slot_count;
    int obs_start, obs_count;
    int portal_start, portal_count;
    float center_x, center_z;
    float obs_extent_x,obs_extent_z;
} QlcgNavChunk;

typedef struct QlcgCampNavCache {
    int32_t faction_id;
    uint32_t territory_revision,farms_revision,construction_revision;
    uint32_t lot_signature,work_signature,usage_epoch;
    float flag_x,flag_z,chair_x,chair_z,chair_yaw;
    bool flag_claimed,chair_generated,build_failed;
    QlcgAffordance *slots;
    int slot_count, slot_cap;
    QlcgNavObstacle *obstacles;
    int obs_count, obs_cap;
    QlcgNavChunk *chunks;
    int chunk_count, chunk_cap;
    QlcgNavPortal *portals;
    int portal_count, portal_cap;
    struct QlcgNavRouteStep *route_steps;
} QlcgCampNavCache;

float qlcg_camp_wrap_dx(const MacroWorld *w, float dx);
void qlcg_camp_nav_free(QlcgCampNavCache *nav);
QlcgCampNavCache *qlcg_camp_nav_sync(const MacroWorld *w, const TerritoryFaction *f,
                                     struct QlcgDollLifeCamp *camp);
void qlcg_camp_nav_clear_usage(QlcgCampNavCache *nav);
bool qlcg_camp_nav_mark_used(QlcgCampNavCache *nav, int slot_idx, uint32_t owner_id);
int qlcg_camp_seat_at(const QlcgCampNavCache *nav,float x,float z,float radius);
int qlcg_camp_find_slot(const QlcgCampNavCache *nav, QlcgAffordanceKind kind, bool named,
                        float from_x, float from_z, uint32_t self_id,
                        float avoid_x, float avoid_z);
int qlcg_camp_find_seat(const QlcgCampNavCache *nav, bool named,
                        float from_x, float from_z, uint32_t self_id);
int qlcg_camp_resolve_home(const QlcgCampNavCache *nav, const struct QlcgDollLifeCamp *camp,
                           struct QlcgDollLifeResident *r);
int qlcg_camp_nav_route(QlcgCampNavCache *nav, float sx, float sz,
                        float gx, float gz, float out_x[], float out_z[], int max_pts);
int qlcg_camp_nav_obstacles_near(const QlcgCampNavCache *nav, float x, float z,
                                 float radius, QlcgWatchObstacle *out, int cap);
bool qlcg_camp_seat_occupied(const MacroWorld *w, const TerritoryFaction *f,
                             float camp_rel_x, float camp_rel_z);

#endif
