#ifndef QLCG_TERRAIN_VIEW_H
#define QLCG_TERRAIN_VIEW_H

#include "ground_detail.h"
#include "terrain3d/road_textures.h"
#include "astronomy_render.h"
#include "prop_sprites.h"

#include "core/config.h"
#include "systems/world/planet_macro.h"
#include "systems/world/caves/cave_works.h"
#include "systems/world/caves/world_caves.h"
#include "systems/dolls/doll_combat.h"
#include "systems/world/settlement/world_settlement.h"
#include "ui/ui_core.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/model/plants/plant_def.h"
#include "systems/model/plants/plant_forms.h"
#include "systems/model/rocks/rock_def.h"
#include "systems/model/rocks/rock_material.h"
#include "systems/model/shore/shore_models.h"

/* 准星射线检视结果 */
typedef enum {
    AIM_HIT_NONE = 0,
    AIM_HIT_GROUND,
    AIM_HIT_WATER,
    AIM_HIT_PLANT,
    AIM_HIT_ROCK,
    AIM_HIT_FLAG,
    AIM_HIT_DOLL,
    AIM_HIT_WORKBENCH,
    AIM_HIT_SEAT,
    AIM_HIT_ORE,
    AIM_HIT_TORCH,
    AIM_HIT_SPELEOTHEM
} AimHitKind;

#define QLCG_RETICLE_REACH 6.0f

typedef QlcgDollRef TerrainDollRef;

typedef struct {
    AimHitKind kind;
    float      lx, ly, lz;
    float      wx, wz;
    float      dist_m;
    TerrainDollRef doll;
    QlcgDollHitPart doll_part;
    char       title[64];
    char       detail1[96];
    char       detail2[96];
} AimProbeResult;

typedef struct {
    AimHitKind kind;
    float wx, wy, wz;
    float ray[3];
    float surface_normal[3];
    float distance, size;
    int prop_kind, category, state;
    TerrainDollRef doll;
    QlcgDollHitPart doll_part;
    float model_origin[3];
    int model_key;
    uint32_t ore_cave;
    float ore_anchor_x,ore_anchor_z;
    uint8_t ore_segment,ore_element;
    QlcgSeatMount seat;
} TerrainToolHit;

typedef struct {
    QlcgSeatMount mount;
    QlcgDollSeat pose;
    float return_dx,return_dz,return_floor;
    bool anchored;
} TerrainPlayerSeat;

typedef struct {
    TerrainToolHit target;
    InventoryItem item;
    float elapsed, duration;
    bool active, completed;
} TerrainToolWork;

typedef struct {
    bool active,foreground;
    float origin[3],view_origin[3],height;
    double now;
} TerrainHeldTorch;

struct TerrainRenderer;
bool qlcg_terrain_bed_target(const struct TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,float reach,TerrainToolHit *hit);
bool qlcg_terrain_tool_target(const struct TerrainRenderer *tr, const RegionData *reg,
                              const MacroWorld *w, float reach, TerrainToolHit *hit);
bool qlcg_terrain_strike_target(const struct TerrainRenderer *tr,const RegionData *reg,
                                const MacroWorld *w,float reach,TerrainToolHit *hit);

/* 单个物种的植物批次：一份网格 + 一组实例 */
#define QLCG_PLANT_FORM_SLOTS (PLANT_HANGING_FORM * 2)
#define QLCG_MAX_PLANT_BATCH (255 * PD_SEASON_COUNT * QLCG_PLANT_FORM_SLOTS)

/* 批次键按真实形态区分，简模与普通模型不合并 */
static inline int qlcg_plant_batch_key(int species, int season, int form) {
    return (species * PD_SEASON_COUNT + season) * QLCG_PLANT_FORM_SLOTS + form;
}

typedef struct {
    float min[3], max[3];
} TerrainBounds;

enum { QL_VIEW_MAIN, QL_VIEW_REFLECT_A, QL_VIEW_REFLECT_B, QL_VIEW_SHADOW, QL_VIEW_SHADOW_NEAR, QL_VIEW_COUNT };
typedef struct {
    GLuint vao[3], buffer[3];
    int cursor, count, capacity[3];
    float matrix[16];
    float range_xz[3];
    uint64_t version;
    bool valid;
} TerrainInstanceView;

typedef struct {
    int    species;
    int    form;
    int    season;
    int    category;   /* 分类，决定灌木与草类风摆 */
    GLuint vao, vbo, ebo, inst_vbo;
    int    idx_count;
    int    inst_count;
    int    inst_cap;
    void *all_instances, *visible_instances;
    int cpu_capacity, cached_count;
    float radius, low_y, high_y, wind_pad, height;
    uint64_t content_version;
    TerrainInstanceView *views;
} PlantBatch;

/* 植物实例：位置/朝向/缩放/风速等级 */
typedef struct {
    float x, y, z;
    float rot;
    float scale;
    float level;
} PlantInstGPU;

/* 远景贴图实例：位置/尺寸/UV/朝向/时间 */
typedef struct {
    float x, y, z;
    float w, h;
    float u0, v0, u1, v1;
    float rot;
    float shade;
    float birth;
} FarPropInst;

/* 远景实例出现时间表（key→ms），用于清理 */
typedef struct {
    unsigned long long key;
    double t0;
    unsigned int gen;
} PropFadeEnt;

bool qlcg_plant_batch_setup(PlantBatch *b, int species, int form, int season);
#define QLCG_MAX_ROCK_BATCH (ROCK_CATALOG_CAPACITY + CORAL_MODEL_COUNT * SHORE_FORM_COUNT * CORAL_PALETTE_COUNT + ROCK_ORE_COUNT + ROCK_SPELEOTHEM_COUNT)
bool qlcg_rock_batch_setup(PlantBatch *b, int index, int form, int season, int chunk);
struct TerrainRenderer;
void qlcg_rock_batches_clear(struct TerrainRenderer *tr);
void qlcg_plant_batch_instances(PlantBatch *b, const PlantInstGPU *inst, int count);
typedef struct TerrainRenderer TerrainRenderer;
enum {
    WATER_MIRROR_SEA=1, WATER_MIRROR_STILL, WATER_MIRROR_RIVER, WATER_MIRROR_POOL,
    WATER_MIRROR_TYPES=4
};
typedef struct {
    float x,y,z,area;
} WaterMirrorPatch;
typedef struct {
    GLuint framebuffer,texture,depth;
    int width,height,valid,kind;
    uint32_t seed;
    float x,y,z,radius,score,matrix[16];
} WaterReflection;
void qlcg_plant_batches_clear(TerrainRenderer *tr);

typedef struct {
    float x,y,z,dx,dz;
    float half_width,drop,strength;
} TerrainWaterImpact;

enum { TERRAIN_STREAM_IMPACTS=3 };

typedef struct {
    struct {
        GLuint vao,vbo;
        uint32_t mesh,ice,water,surface,delta;
        int stream_count,river_count,count;
        TerrainWaterImpact stream_impacts[TERRAIN_STREAM_IMPACTS];
        TerrainWaterImpact curtain_impacts[QLCG_CAVE_CHUNK_MAX];
        float widths[QLCG_CAVE_CHUNK_MAX];
        bool ready,caves;
    } falls;
    GLuint water_vao, water_vbo, water_ebo;
    GLuint cave_water_vao,cave_water_vbo;
    int cave_water_vertices;
    uint32_t cave_water_revision,cave_water_surface,cave_water_delta,river_revision;
    bool cave_water_ready;
    GLuint road_vao,road_instances;
    int road_count;
    bool road_surface;
    GLuint cliff_vao, cliff_vbo;
    int cliff_vertex_count;
    GLuint cave_vao, cave_vbo;
    int cave_vertex_count;
    GLuint cutout_ebo;
    int cutout_idx_count;
    bool has_cutout;
    TerrainWaterImpact fall_emitters[4];
    WaterMirrorPatch water_patches[WATER_MIRROR_TYPES];
    int    water_idx_count,stream_base_count;
    GLuint ice_ebo;
    int    ice_idx_count;
    uint64_t serial;
    uint32_t revision;
    uint32_t ice_rev;        /* 已上传的冰版本 */
    uint32_t lot_sig;
    uint32_t territory_rev;
    int    terrain_slot;
    TerrainBounds bounds;
    bool   cliff_detail;
    bool   cave_deferred;
    bool   cave_visible;
    bool   terrain_ready;    /* 地形顶点已写入共享缓冲 */
    bool   paint_dirty;
} TerrainChunkGPU;

/* 浮冰与裂纹的固定实例池 */
#define QLCG_ICE_FLOW_TEMPLATES  4
#define QLCG_ICE_FLOW_NATURAL   256
#define QLCG_ICE_FLOW_FRAGMENT  128
#define QLCG_ICE_CRACK_MAX       32

typedef struct {
    float x, y, z;
    float rot, scale, thickness, alpha;
    float yaw_spin, phase;
    uint8_t kind;    /* 0 天然 1 破冰碎片 */
    uint8_t tpl;
    bool  used;
} IceFlowInst;

typedef struct {
    float x, y, z, rot, size, damage, decay;
} IceCrackInst;

typedef struct {
    GLuint ice_prog;      /* 浮冰与碎片 */
    GLuint ice_top_prog;  /* 冰顶与冰底 */
    GLuint ice_tpl_vao[QLCG_ICE_FLOW_TEMPLATES];
    GLuint ice_tpl_vbo[QLCG_ICE_FLOW_TEMPLATES];
    GLuint ice_tpl_ebo[QLCG_ICE_FLOW_TEMPLATES];
    int    ice_tpl_idx[QLCG_ICE_FLOW_TEMPLATES];
    int    ice_tpl_vert[QLCG_ICE_FLOW_TEMPLATES];
    GLuint ice_inst_vbo;
    float flow_buf[(QLCG_ICE_FLOW_NATURAL + QLCG_ICE_FLOW_FRAGMENT) * 8];
    IceFlowInst ice_pool[QLCG_ICE_FLOW_NATURAL + QLCG_ICE_FLOW_FRAGMENT];
    int    ice_flow_count[QLCG_ICE_FLOW_TEMPLATES];
    GLuint crack_prog;
    GLuint crack_vao, crack_vbo;
    IceCrackInst cracks[QLCG_ICE_CRACK_MAX];
    int    crack_count;
    float  crack_buf[QLCG_ICE_CRACK_MAX * 8 * 8];
    int    crack_vert_count;
    int    ice_seed_cursor;
    float  ice_seed_timer;
} IceVisual;

/* 一帧玩家输入快照：键盘与触屏虚拟键已汇总 */
typedef struct {
    bool forward, back, left, right;
    bool jump, sprint, crouch;
    bool inspect_plants;
    bool jump_pressed;   /* 本帧刚按下（边沿），双击浮空用 */
} PlayerInput;

/* 运动学中间量：供自检与 F12 面板读，不参与计算 */
typedef struct {
    float speed;     /* 目标水平速度（已含身高与植被修正） */
    float accel;     /* 加速度系数 */
    float brush;     /* 植被减速系数 */
    float step_h;    /* 自动上台阶高度 */
    float eye_off;   /* 眼高偏移 */
} PlayerMotionDebug;

typedef enum {
    TERRAIN_EDIT_NONE, TERRAIN_EDIT_ROUND, TERRAIN_EDIT_BOX,
    TERRAIN_EDIT_CHANNEL, TERRAIN_EDIT_BENT_CHANNEL
} TerrainEditShape;

typedef struct {
    TerrainEditShape shape;
    double x0,z0,x1,z1;
    double limits[4];
    float radius,bend;
    bool clipped;
} TerrainEditArea;

struct TerrainRenderer {
    TerrainDollRef controlled_doll;
    float controlled_doll_height;
    float last_fog_far, last_frustum[6][4], last_frustum_ox, last_frustum_oz;
    bool last_view_valid;
    int lot_light_count;
    TerrainHeldTorch held_torch;
    float lot_lights[4][4];
    float frame_camera[3], camera_reticle[2], equipment_origin_delta[3];
    bool camera_reticle_visible, external_camera, build_camera, camera_reticle_on_flag;
    float build_ortho;
    const TerrainEditArea *build_edit_area;
    const TerritoryFaction *build_faction;
    const MacroWorld *build_owner;
    bool build_zone_grid;
    const uint8_t *(*build_hidden_parts)(int cx,int cz,int count,uint32_t *revision);
    bool (*build_room_cell)(int cx,int cz);
    int lot_grid_x,lot_grid_z,lot_grid_width,lot_grid_depth,lot_grid_detail; /* metres */
    GLuint tool_program, tool_vao, tool_vbo;
    unsigned tool_sprite_mask;
    double tool_swing_ms[2];
    InventoryItem tool_swing_item[2];
    TerrainToolWork tool_work[2];
    unsigned tool_key_pressed, tool_key_down;
    struct TerrainVisual *visual;
    struct TerrainOutline *outline;
    struct TerrainGrass *grass;
    bool hide_guild_grass;
    struct TerrainSettlementCache *settlements;
    struct TerrainDolls *dolls;
    bool dolls_paused;
    RoadTextures road_textures;
    GLuint road_box_vbo,wagon_vao,wagon_mesh,wagon_poses;
    int wagon_vertices;
    struct TerrainFarms *farms;
    double prepare_deadline, stream_ms, props_cpu_ms;
    double mesh_cpu_ms, upload_cpu_ms, budget_overrun_ms;
    int viewport_w, viewport_h;
    bool preparing;
    struct TerrainMeshJob *mesh_job;
    struct PaintSurfaceCache *paint_surface_cache;
    uint64_t mesh_version;
    uint64_t cave_uploads;
    struct TerrainPropCache *prop_cache;
    float props_x, props_z;
    /* 玩家相机与物理状态 */
    float x, y, z;
    float vx, vy, vz;
    float yaw, pitch;
    bool  flying;
    bool  in_water;
    bool  on_ground;
    TerrainPlayerSeat seat;
    bool  blocked_forward;
    int   plant_contacts;
    BlockFeedback block_feedback;
    float crouch_offset;      /* 蹲下时眼高下移量 */
    float step_offset;        /* 自动上台阶的镜头平滑量 */
    PlayerMotionDebug motion; /* 上帧运动学中间量，只读 */
    double last_jump_tap_ms;  /* 上一次跳跃键按下的时刻，双击浮空用 */
    bool  mouse_captured;
    char  status_text[96];

    /* 地形网格：共享大 VBO，逐块偏移 */
    GLuint terrain_prog;
    GLuint terrain_vao, terrain_ebo;
    GLuint terrain_vbo;
    int    terrain_capacity;
    int    terrain_next_slot, terrain_free_count;
    uint16_t terrain_free_slots[QLCG_STREAM_CAP];
    int    terrain_idx_count;
    int    terrain_lod_off;      /* 半 LOD 索引段在 EBO 中的起点 */
    int    terrain_lod_count;
    float  terrain_origin_x, terrain_origin_z;   /* 上传时用的 region 中心 */
    GLsizei *md_count;      /* 每帧可见块 */
    GLvoid **md_index;
    GLint   *md_base;
    uint16_t cutout_slots[QLCG_STREAM_CAP];

    /* 水体与冰壳 VAO/VBO */
    GLuint water_prog, waterfall_prog, water_mist_prog;
    int    water_idx_count;

    /* 硬件实例化：植被、山石与驻扎旗帜 */
    GLuint prop_prog;
    GLuint tree_vao, tree_vbo, tree_ebo, tree_inst_vbo;
    int    tree_mesh_indices;
    int    tree_inst_count;

    /* 植物：按物种分批的真实网格 */
    GLuint     plant_prog;
    PlantBatch plants[QLCG_MAX_PLANT_BATCH];
    int        plant_batch_count;
    PlantBatch rocks[QLCG_MAX_ROCK_BATCH];
    int        rock_batch_count;
    int        rock_inst_total;
    int        plant_inst_total;
    int        plant_season;
    bool sprite_atlas_requested;
    PropSprites sprites;      /* 远景四季贴图图集 */

    /* 远景贴图两批：交叉面片与 billboard */
    GLuint far_prog;
    GLuint far_cross_vao, far_cross_vbo, far_cross_ebo, far_cross_inst;
    int    far_cross_idx, far_cross_count, far_cross_cap;
    GLuint far_bill_vao, far_bill_vbo, far_bill_ebo, far_bill_inst;
    int    far_bill_idx, far_bill_count, far_bill_cap;
    bool   msaa_active;       /* 离屏缓冲是否带 MSAA，决定贴图边缘方式 */
    void *far_source[2], *far_visible[2];
    int far_cpu_cap[2],far_cached_count[2];
    uint64_t far_version[2];
    TerrainInstanceView far_views[2][QL_VIEW_COUNT];
    PropFadeEnt *far_fade;    /* 实例淡入时间表 */
    int    far_fade_cap;
    unsigned int far_fade_gen;
    int    far_fade_dead;
    double fade_origin_ms;    /* 淡入计时起点（会话相对） */

    GLuint rock_vao, rock_vbo, rock_ebo, rock_inst_vbo;
    int    rock_mesh_indices;
    int    rock_inst_count;

    GLuint flag_vao, flag_vbo, flag_ebo, flag_inst_vbo;
    GLuint flag_prog;
    int    flag_mesh_indices;
    int    flag_mesh_verts;
    int    flag_inst_count;

    /* 天空穹顶与全天候雨雪沙尘粒子 */
    AstraRenderer astronomy;
    GLuint sky_prog;
    GLuint sky_vao, sky_vbo;
    GLuint weather_prog;
    GLuint spring_prog;
    WaterReflection reflection_targets[2];
    AstraFrame frame_astronomy;
    SkyClimate frame_sky;
    bool frame_has_astronomy;
    int reflection_pass;
    float equipment_beam[4], equipment_night_vision, equipment_aquatic_vision;
    float equipment_wear_fraction[INV_SLOT_ACCESSORY_3+1];
    float camera_cave_darkness, equipment_beam_range;
    const struct MacroWorld *cave_observed_world;
    uint64_t cave_observed_stream;
    double cave_observed_x,cave_observed_z;
    float cave_observed_y;
    uint32_t cave_observed_surface,cave_observed_topology;
    float reflection_plane;
    GLuint weather_vao, weather_vbo;
    struct {
        GLuint texture;
        bool valid, active;
        int cx,cz;
        uint64_t serial[25];
        uint32_t revision[25];
        float minimum;
    } rain_roof;

    /* 地面材质纹理：五个气候带各一张 256m 周期图 */
    GLuint ground_tex[QLCG_GROUND_BAND_N];
    GLuint ground_grain_tex;
    GLuint water_detail_tex;
    GLuint cave_soil_tex;
    bool   gpu_ready;               /* 3D 地形着色器与纹理就绪 */
    double anchor_x, anchor_z;      /* 宏观格锚点，顶点坐标基准 */
    int    anchor_cell_x, anchor_cell_z;

    /* 当前天气与准星检视 */
    WeatherSystem         weather_sys;
    const WeatherProfile *cur_weather;
    WeatherVisual         weather_visual;
    AimProbeResult        aim;
    TerrainToolHit        aim_target;
    struct {
        const RegionData *region;
        const MacroWorld *world;
        float pose[5];
        uint64_t stream,mesh,props,dolls;
        uint32_t delta,surface,territory,farms,region_revision;
        int measurement,locale,season;
        uint32_t water_revision;
        double water_minute;
        bool valid,inspecting,highlight,artificial;
    } probe_cache;

    /* 3D 自由自然工程笔刷与样条河流改道 */
    EngToolType           eng_tool;
    float                 brush_radius;
    bool                  has_hover;
    float                 hover_lx, hover_ly, hover_lz;
    CavePoint             tunnel_points[CAVE_ROUTE_POINTS];
    int                   tunnel_count;
    CaveRoute             tunnel_preview;
    CaveWorkResult        tunnel_check;
    bool                  tunnel_preview_visible;
    float                 tunnel_mvp[16];
    float                 river_pts_x[16];
    float                 river_pts_z[16];
    int                   river_pt_count;
    float                 river_width_m;
    float                 river_depth_m;
    float                 river_meander;

    /* 冰顶/冰底 pass、浮冰池与裂纹 */
    IceVisual ice_vis;
    float     ice_lift;

    float                 cam_shake;
    float                 wind_strength;
    float                 rain_override;
    float                 precip_intensity;  /* 降水强度 0..1 */
    bool                  cave_weather_sheltered;
    double                weather_unix_ms;   /* 天气采样时刻 */
    uint32_t              props_weather_stamp; /* 分钟+强制天气，驱动风等级刷新 */
    double                upload_ms;
    TerrainChunkGPU       *chunks;
    RegionStream          *bound_stream;
    uint64_t               bound_stream_identity;
    float                 probe_plant_radius;
    unsigned              synced_unloads;
    uint64_t              props_revision;
    uint32_t              props_caravan_revision;
    uint64_t              props_mesh_version;
    double                props_ms;
    int                   props_distance;
    int                   props_form;
    int                   props_detail_distance;
    int                   props_contact_cutoff;
    uint64_t              props_contact_revision;
};

const PlantBatch *qlcg_terrain_plant_batch(const TerrainRenderer *tr,int key);
bool qlcg_terrain_plant_rendered(const TerrainRenderer *tr,const RegionData *reg,const RegionData *chunk,int index);
void qlcg_terrain_prepare_frame(TerrainRenderer *tr, RegionData *reg, const GameSettings *s);
void qlcg_terrain_require_ground(RegionData *reg, float x, float z);
void qlcg_terrain_gpu_release(TerrainRenderer *tr);
bool qlcg_terrain_gpu_restore(TerrainRenderer *tr);
bool qlcg_terrain_init_cpu(TerrainRenderer *tr);
bool qlcg_terrain_ensure_gpu(TerrainRenderer *tr);
bool qlcg_terrain_init(TerrainRenderer *tr);
void qlcg_terrain_release_scene(TerrainRenderer *tr);
void qlcg_terrain_shutdown(TerrainRenderer *tr);
/* 冰视觉：浮冰实例池与裂纹反馈 */
bool qlcg_ice_visual_init(TerrainRenderer *tr);
void qlcg_ice_visual_shutdown(TerrainRenderer *tr);
void qlcg_ice_visual_update(TerrainRenderer *tr, RegionData *reg, const MacroWorld *w, float dt);
void qlcg_ice_visual_reset(TerrainRenderer *tr);
void qlcg_ice_visual_spawn_fragments(TerrainRenderer *tr, float wx, float wy, float wz, int count);
void qlcg_ice_visual_spawn_rim(TerrainRenderer *tr, float wx, float wy, float wz, float half, int count);
void qlcg_ice_visual_cracks_clear(TerrainRenderer *tr);
void qlcg_ice_visual_crack_add(TerrainRenderer *tr, float wx, float wy, float wz,
                               float size, float damage);
void qlcg_ice_visual_draw_flow(TerrainRenderer *tr, const float *mvp, const float *cam,
                               const float *fog_col, float fog_near, float fog_far,
                               float light_scale,
                               const float *sun, const float *tint, float time);
void qlcg_ice_visual_draw_cracks(TerrainRenderer *tr, const float *mvp, const float *cam,
                                 const float *fog_col, float fog_near, float fog_far,
                                 float light_scale);
int  qlcg_ice_visual_flow_count(const TerrainRenderer *tr);
void qlcg_terrain_upload_region(TerrainRenderer *tr, const RegionData *reg, const GameSettings *s);
void qlcg_terrain_clear_chunks(TerrainRenderer *tr);
void qlcg_terrain_stream_update(TerrainRenderer *tr, RegionData *reg, const GameSettings *s);
/* 植被季节：0 春 1 夏 2 秋 3 冬 */
void qlcg_terrain_set_season(TerrainRenderer *tr, int season_idx);
void qlcg_terrain_place_player_at_spawn(TerrainRenderer *tr, const RegionData *reg, const GameSettings *s);
bool qlcg_terrain_seat_offer(const TerrainRenderer *tr,const RegionData *reg,QlcgSeatMount *seat);
bool qlcg_terrain_sit(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s,QlcgDollBody body);
void qlcg_terrain_stand(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s);
void qlcg_terrain_set_spirit_walk(TerrainRenderer *tr,RegionData *reg,MacroWorld *w,
                                  const GameSettings *s,bool enabled);
void qlcg_terrain_update_player(TerrainRenderer *tr, RegionData *reg, MacroWorld *w,
                                const GameSettings *s, const CalendarClock *clk,
                                const PlayerInput *in, float dt);
bool qlcg_terrain_view_camera(const TerrainRenderer *tr,const RegionData *reg,
                               const GameSettings *settings,float position[3]);
bool qlcg_terrain_raycast(const TerrainRenderer *tr, const RegionData *reg,
                          float ray_ox, float ray_oy, float ray_oz,
                          float ray_dx, float ray_dy, float ray_dz,
                          float *out_lx, float *out_ly, float *out_lz, float *out_dist);
void qlcg_terrain_update_aim_probe(TerrainRenderer *tr, const RegionData *reg,
                                   const MacroWorld *w, const GameSettings *s, bool inspect_plants);
void qlcg_terrain_render(TerrainRenderer *tr, const RegionData *reg, const MacroWorld *w,
                         const CalendarClock *clk, int utc_offset_min,
                         const GameSettings *s, int win_w, int win_h);

/* 地面材质纹理：启动时生成五个气候带的可平铺贴图 */
void qlcg_ground_tex_init(TerrainRenderer *tr);

#endif /* QLCG_TERRAIN_VIEW_H */
