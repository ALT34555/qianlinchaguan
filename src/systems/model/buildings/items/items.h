#ifndef QLCG_BUILDING_ITEMS_H
#define QLCG_BUILDING_ITEMS_H

#include "systems/model/buildings/building_model.h"
#include "systems/model/buildings/items/roofs/roof_shape.h"

enum {
    QLCG_BUILDING_ITEM_BASE = 32768,
    QLCG_BUILDING_ITEM_FIXED_LIMIT = 0xa000,
    QLCG_BUILDING_ITEM_HAND_COUNT = 10,
    QLCG_BUILDING_ITEM_GENERATED_BASE = QLCG_BUILDING_ITEM_BASE + QLCG_BUILDING_ITEM_HAND_COUNT,
    QLCG_BUILDING_FITTED_BASE = 0x18000,
    QLCG_BUILDING_ITEM_ID_BYTES = 160
};

typedef enum {
    QLCG_ITEM_NONE,
    QLCG_ITEM_WALL,
    QLCG_ITEM_FENCE,
    QLCG_ITEM_ROOF,
    QLCG_ITEM_WINDOW,
    QLCG_ITEM_DOOR,
    QLCG_ITEM_SEAT,
    QLCG_ITEM_GARDEN,
    QLCG_ITEM_LIVESTOCK,
    QLCG_ITEM_LIGHT,
    QLCG_ITEM_FIRE,
    QLCG_ITEM_WORKBENCH,
    QLCG_ITEM_FRAME,
    QLCG_ITEM_PLATFORM,
    QLCG_ITEM_TABLE,
    QLCG_ITEM_DECORATING,
    QLCG_ITEM_TENT,
    QLCG_ITEM_RESTING,
    QLCG_ITEM_CHAIR,
    QLCG_ITEM_MAT,
    QLCG_ITEM_STOOL,
    QLCG_ITEM_BENCH,
    QLCG_ITEM_PENDANT,
    QLCG_ITEM_TABLE_LAMP,
    QLCG_ITEM_FLOOR_LAMP,
    QLCG_ITEM_WALL_LAMP,
    QLCG_ITEM_COOKING_FIRE,
    QLCG_ITEM_TORCH,
    QLCG_ITEM_FLOOR_DECOR,
    QLCG_ITEM_TABLE_DECOR,
    QLCG_ITEM_WALL_DECOR,
    QLCG_ITEM_STAIRS,
    QLCG_ITEM_LADDER,
    QLCG_ITEM_STAIRCASE,
    QLCG_ITEM_PILLAR,
    QLCG_ITEM_ROOF_FRAME,
    QLCG_ITEM_ROOF_DECOR,
    QLCG_ITEM_FOUNDATION,
    QLCG_ITEM_FLOOR_TILE,
    QLCG_ITEM_FLOOR_WOOD,
    QLCG_ITEM_FLOOR_STONE,
    QLCG_ITEM_FLOOR_BRICK,
    QLCG_ITEM_FLOOR_EARTH,
    QLCG_ITEM_FLOOR_OTHER,
    QLCG_ITEM_CATALOG_KIND_COUNT,
    QLCG_ITEM_ROOF_TILE=QLCG_ITEM_CATALOG_KIND_COUNT,
    QLCG_ITEM_GABLE_WALL,
    QLCG_ITEM_KIND_COUNT
} QlcgBuildingItemKind;

typedef struct {
    int socket_index;
    float width, height;
} QlcgItemOpening;

typedef struct {
    float x,y,half_width,half_height;
    bool diamond;
} QlcgWindowOpening;

enum {
    QLCG_WALL_SHELL, QLCG_WALL_TOP, QLCG_WALL_FOOT, QLCG_WALL_LEFT, QLCG_WALL_RIGHT,
    QLCG_WALL_TOP_LEFT, QLCG_WALL_TOP_RIGHT, QLCG_WALL_FOOT_LEFT, QLCG_WALL_FOOT_RIGHT,
    QLCG_WALL_ROLE_COUNT
};

typedef struct {
    unsigned first,count;
    uint8_t role;
} QlcgAdaptiveWallRun;

typedef struct {
    int handle;
    QlcgBuildingItemKind category;
    QlcgBuildingModel model;
    unsigned offset, vertices, indices;
    float mount_width, mount_height, mount_depth;
    const QlcgItemOpening *openings;
    int opening_count;
    QlcgBuildingItemKind subtype;
    const QlcgAdaptiveWallRun *wall_runs;
    unsigned wall_run_count;
    uint8_t roof_role;
    uint16_t roof_clearance_mm;
} QlcgBuildingItem;

const QlcgBuildingItem *qlcg_building_item_from_handle(int handle);
const QlcgBuildingItem *qlcg_building_item_find(const char *id);
int qlcg_building_item_handle(const char *id);
bool qlcg_building_item_handmade(const QlcgBuildingItem *item);
bool qlcg_building_item_in_ornament_pack(int handle);
int qlcg_building_item_count(void);
const QlcgBuildingItem *qlcg_building_item_at(int index);
const char *qlcg_building_item_socket(const QlcgBuildingItem *item);
bool qlcg_building_item_allows_hearth(int handle);
bool qlcg_building_item_available(const QlcgBuildingItem *item, int level);
int qlcg_building_item_card_handle(int handle);
int qlcg_building_item_next_spec(int handle);
unsigned qlcg_building_item_roof_finish(int handle);
bool qlcg_building_item_frame_beam(int handle,int slot,BuildingCollider *beam);
int qlcg_building_item_fitted(int base,unsigned width_cm,unsigned height_cm,unsigned depth_cm);
enum { QLCG_FOUNDATION_MAX_SIDE_CM=3200, QLCG_FOUNDATION_MAX_LIFT_CM=3200 };
typedef struct { uint16_t width,depth,lift,drop; } QlcgFoundationSpec;
bool qlcg_building_foundation_info(int handle,QlcgFoundationSpec *spec);
int qlcg_building_foundation_fitted(int handle,QlcgFoundationSpec spec);
bool qlcg_building_roof_info(int handle,QlcgRoofSpec *spec);
int qlcg_building_roof_fitted(int style,QlcgRoofSpec spec);
int qlcg_building_roof_sample(int style);
bool qlcg_roof_uses_source_mesh(int style);
int qlcg_roof_tile_material(int style);
int qlcg_roof_tile_style(int material);
enum { ROOF_DECOR_RIDGE=1,ROOF_DECOR_EAVE,ROOF_DECOR_DECK };
int qlcg_roof_ornament_role(int handle);
/* 已装窗净开口（XY 平面） */
bool qlcg_building_window_opening(int handle,QlcgWindowOpening *out);
void qlcg_window_outline(const QlcgWindowOpening *opening,float xy[4][2]);
/* 窗款原有的芯面材质，返回 -1 表示不是窗。 */
int qlcg_building_window_pane_material(int handle);
int qlcg_building_item_wall_pillar(int wall_handle);
/* 原点为墙角外侧交点，两条墙臂朝本地 -X、-Z。 */
int qlcg_building_item_wall_corner(int wall_handle,unsigned height_cm);
bool qlcg_building_item_fit_info(int handle,int *base,unsigned *width_cm,unsigned *height_cm,unsigned *depth_cm);
bool qlcg_building_item_load_fitted(int handle);
void qlcg_building_item_fit_clear(void);
void qlcg_building_items_init(void);
void qlcg_building_items_free(void);

#endif
