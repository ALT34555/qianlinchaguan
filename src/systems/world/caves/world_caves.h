#ifndef QLCG_WORLD_CAVES_H
#define QLCG_WORLD_CAVES_H

#include "core/config.h"
#include <stdbool.h>
#include <stdint.h>

struct MacroWorld;
struct RegionData;

enum { QLCG_CAVES_NONE = 0, QLCG_CAVES_LANDFORMS = 5 };


enum { CAVE_FORM_NONE, CAVE_FORM_BEDDING, CAVE_FORM_KEYHOLE, CAVE_FORM_PILLAR_HALL,
       CAVE_FORM_ROCK_BRIDGE, CAVE_FORM_FAULT, CAVE_FORM_SEA_WINDOW, CAVE_FORM_RIVER };
enum { CAVE_SEG_NONE, CAVE_SEG_WALK, CAVE_SEG_HALL, CAVE_SEG_BANK, CAVE_SEG_SHELF,
       CAVE_SEG_CHANNEL, CAVE_SEG_SHAFT, CAVE_SEG_WINDOW, CAVE_SEG_JOINT };
enum { CAVE_WATER_NONE, CAVE_WATER_LEVEL, CAVE_WATER_SLOPE, CAVE_WATER_FALL };

typedef struct {
    int cell, source;
    float arc, level, bed;
    uint8_t kind;
} QlcgCaveRiverPort;

typedef enum {
    CAVE_KIND_CLIFF_CAVE = 0,
    CAVE_KIND_NATURAL_TUNNEL = 1,
    CAVE_KIND_CIV_TUNNEL = 2,
    CAVE_KIND_UNDERGROUND_TUNNEL = 3,
    CAVE_KIND_HAND_EDIT = 4,
    CAVE_KIND_SEA = 5, CAVE_KIND_CURTAIN = 6, CAVE_KIND_POND = 7
} QlcgCaveKind;

enum { QLCG_CAVE_MAX_SEGS = 12, QLCG_CAVE_CHUNK_MAX = 8, QLCG_ORE_MAX_ELEMENTS = 8 };
enum { QLCG_ORE_GROUPS=3, QLCG_ORE_BODY_KEYS=QLCG_CAVE_MAX_SEGS*QLCG_ORE_GROUPS,
       QLCG_ORE_KEYS=2*QLCG_ORE_BODY_KEYS, QLCG_ORE_MAX_HINTS=5 };

typedef struct { int8_t x,y,z; } QlcgOreOffset;
typedef struct {
    float anchor_x,anchor_y,anchor_z,x_offset,y,z_offset,diameter,yaw;
    QlcgOreOffset hints[QLCG_ORE_MAX_HINTS];
    uint8_t kind,count,hint_count;
} QlcgOreBody;

/* 洞穴骨架分段 */
typedef struct {
    float ax, ay, az;
    float bx, by, bz;
    float rx, ry;
    float cap_rx;
    float floor_flat, noise_amp;
    float sky_a, sky_b;
    float ore_dx, ore_y, ore_dz;
    float ore_anchor_x, ore_anchor_z;
    QlcgOreOffset ore_pieces[QLCG_ORE_MAX_ELEMENTS];
    QlcgOreBody ores[QLCG_ORE_GROUPS];
    uint8_t portal_mask;
    uint8_t fissure_axis; /* 0 为拱廊，1 至 8 为裂隙走向 */
    uint8_t ore_kind,ore_count;
    uint8_t feature, water_kind;
    float water_a, water_b, water_half_width;
} QlcgCaveSegment;

/* 单条洞穴或隧道骨架 */
typedef struct {
    uint32_t id;
    uint8_t kind, seg_count, portal_count;
    bool shelter;
    uint8_t landform, secondary_form, main_count, spring_outlet;
    uint32_t joint_id;
    float river_flow;
    QlcgCaveRiverPort river_intake, river_outlet;
    float water_level, spring_rate, lip_level, curtain_width, spring_head;
    float min_x, min_y, min_z;
    float max_x, max_y, max_z;
    float portal_x[2], portal_y[2], portal_z[2], portal_r[2];
    union {
        QlcgCaveSegment segs[QLCG_CAVE_MAX_SEGS];
        struct { float x,y,z; uint8_t cells[128]; bool filter; } hand;
    };
} QlcgCave;

static inline int qlcg_cave_water_segments(const QlcgCave *c) {
    return c->seg_count+(c->spring_outlet!=0);
}

/* 开放式密度与生成阈值 */
typedef struct {
    float cliff_cave_chance;
    float tunnel_chance;
    float civ_tunnel_density;
    float min_slope_cave;
    float min_slope_tunnel;
    float min_cover_m;
    float underground_chance;
    float underground_entrance_chance;
} QlcgCaveConfig;

/* 区块内挂载的洞穴数据 */
typedef struct QlcgChunkCaves {
    int count;
    bool has_cutout, buried_only, has_river;
    uint8_t portal_cutout[CHUNK_CELLS * CHUNK_CELLS];
    float min_y, max_y;
    QlcgCave caves[];
} QlcgChunkCaves;

QlcgCaveConfig qlcg_cave_default_config(void);
void qlcg_caves_world_free(struct MacroWorld *w);
bool qlcg_caves_capture_geology(struct MacroWorld *w);
void qlcg_caves_refresh_reservations(struct MacroWorld *w);
void qlcg_cave_sample_ground(const struct MacroWorld *w, float x, float z, float *h, float *water);

/* 水文洞源协同契约 */
enum { CAVE_LATTICE_M = 160 };
bool qlcg_cave_is_geology_survey(const struct MacroWorld *w);
const struct MacroWorld *qlcg_cave_geology_view(const struct MacroWorld *w);
bool qlcg_cave_source_site(const struct MacroWorld *w, int ix, int iz, int owner, bool create, QlcgCave *out);
bool qlcg_cave_portal_reserved(const struct MacroWorld *w, float x, float z);
float qlcg_cave_shape_at(const QlcgCave *c, float x, float y, float z);

QlcgChunkCaves *qlcg_chunk_caves_build(const struct MacroWorld *w,
                                       const struct RegionData *reg,
                                       const QlcgCaveConfig *cfg);
void qlcg_chunk_caves_free(QlcgChunkCaves *caves);

float qlcg_cave_cavity_at(const struct RegionData *chunk, float lx, float y, float lz,
                          float *out_sky);
float qlcg_cave_air_at(const struct RegionData *reg, float lx, float y, float lz);
bool qlcg_cave_environment(const struct RegionData *reg, float lx, float y, float lz, float *sky);
float qlcg_cave_sky_vis(const struct RegionData *reg, float lx, float y, float lz);
float qlcg_cave_ambient_temperature(const struct RegionData *reg,const struct MacroWorld *w,
                                    float x,float y,float z,float surface_temp,bool *sheltered);
float qlcg_cave_floor_below(const struct RegionData *reg,float x,float z,float ground,float feet,float height);
float qlcg_cave_support_at(const struct RegionData *reg, float x, float z, float feet, float height);
bool qlcg_cave_is_inside(const struct RegionData *reg, float lx, float y, float lz);
float qlcg_cave_rain_surface(const struct RegionData *reg,float lx,float lz);
bool qlcg_cave_portal_overlap(const struct RegionData *reg, float lx, float lz, float pad);
bool qlcg_cave_column(const struct RegionData *reg, float lx, float lz,
                      float ref_feet, float body_h, float *out_floor, float *out_ceil);
bool qlcg_cave_blocked(const struct RegionData *reg, float lx, float feet, float lz,
                       float body_h, float half);
bool qlcg_cave_motion_blocked(const struct RegionData *reg, float x, float feet, float z,
                              float nx, float ny, float nz, float body_h, float half);
bool qlcg_cave_raycast(const struct RegionData *reg,
                       float ox, float oy, float oz,
                       float dx, float dy, float dz, float max_dist,
                       float *out_t, float *out_x, float *out_y, float *out_z);

#endif
