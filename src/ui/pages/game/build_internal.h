#ifndef QLCG_BUILD_INTERNAL_H
#define QLCG_BUILD_INTERNAL_H
#include "panel_build.h"
#include "app/app_state.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/road/world_road.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/contract/world_prop_edit.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/water/world_water_claims.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/world/surface/surface_stream.h"
enum { BUILD_MACRO,BUILD_TERRAIN,BUILD_HOUSE,BUILD_BUY };
enum { FLAG_EDIT,FLAG_ACTIONS,FLAG_DISPATCH,FLAG_STORES,FLAG_HOUSING,FLAG_HISTORY,FLAG_GOVERNANCE };
enum { BUILD_DIALOG_NONE,BUILD_DIALOG_CONFIRM,BUILD_DIALOG_CANCEL,BUILD_DIALOG_SHORT,BUILD_DIALOG_CONVERT,BUILD_DIALOG_REMOVE_FOUNDATION };
enum { B_PLACE,B_MOVE,B_COPY,B_REMOVE,B_FLAG,B_SELECT,B_EXPAND,B_RELEASE,B_TEMPLATE,B_ITEM_EDIT,B_ZONE,B_ROAD,B_RESIZE };
enum { PLAN_PARCEL,PLAN_ZONE,PLAN_TERRITORY,PLAN_ROAD };
enum { PLAN_POINT,PLAN_BOX,PLAN_BRUSH };
enum { ROAD_DRAW,ROAD_GRAB,ROAD_DELETE };
enum { SURFACE_CLOSED,SURFACE_MATERIAL,SURFACE_COLOR };
enum { SURFACE_CUSTOM_FAMILY=QLCG_BMAT_FAMILY_OTHER+1, SURFACE_PRESETS_PER_PAGE=3 };
enum { CATALOG_ROOMS=QLCG_ITEM_KIND_COUNT,CATALOG_YARDS,CATALOG_TEMPLATES };
enum { CAT_MODEL,CAT_LOT,CAT_FARM,CAT_BRUSH,CAT_PLANT,CAT_ROCK,CAT_FLAG,CAT_TEMPLATE,CAT_ZONE,CAT_ROAD };
typedef struct {
    int part,model,source,material,picker,family;
    uint32_t sources,rgb,revision,changed,preview_revision;
    int preset_page;
    unsigned saved_material;
    QlcgBuildingAppearance draft;
    float point[3];
    bool has_point,editor_open,texture_picker,restore_color,roof;
} BuildSurface;
typedef struct {
    UiRect panel,picker,editor;
    float unit,x,y,material_value_width;
    int quick;
    bool connected,entrance;
} BuildSurfaceHud;
typedef enum {
    BI_NONE,BI_BACK,BI_BLOCK,BI_TERRAIN,BI_HOUSE,BI_CHAIR,BI_CHECK,BI_CLOSE,BI_HAND,BI_ROTATE,
    BI_COPY,BI_REMOVE,BI_UNDO,BI_REDO,BI_VIEW,BI_TOP,BI_EYE,BI_GRID,BI_SUN,BI_MOON,BI_SEASON,
    BI_ZOOM_IN,BI_ZOOM_OUT,BI_UP,BI_DOWN,BI_LEFT,BI_RIGHT,BI_PLANT,BI_STONE,
    BI_TRANSPLANT,BI_UPROOT,BI_SUMMER,BI_AUTUMN,BI_WINTER,BI_LOT,BI_ROOM,BI_DOOR,BI_YARD,BI_SEAT,
    BI_LAMP,BI_WALL,BI_BRUSH,BI_ACTION
} BuildIcon;
typedef enum {
    BUILD_STAGE_MACRO = 0,
    BUILD_STAGE_HOUSE = 1,
    BUILD_STAGE_BUY   = 2,
    BUILD_STAGE_COUNT
} BuildStage;

typedef enum { BUILD_FLOOR_ALL, BUILD_FLOOR_ONLY, BUILD_FLOOR_THROUGH } BuildFloorMode;
typedef enum { BUILD_ROOFS_SHOW, BUILD_ROOFS_HIDE, BUILD_ROOFS_WALLS_HIDE } BuildShellMode;
typedef enum { BUILD_ROOM_OFF, BUILD_ROOM_PICK, BUILD_ROOM_EDIT } BuildRoomMode;
typedef struct { int cx,cz,part; } BuildRoomRef;

typedef enum {
    BUILD_HG_FOUNDATION = 0, /* 地基与地面 */
    BUILD_HG_STRUCTURE,      /* 框架与院落 */
    BUILD_HG_WALLS,          /* 墙体与围栏 */
    BUILD_HG_OPENINGS,       /* 门窗洞口 */
    BUILD_HG_ROOF,           /* 屋顶系统 */
    BUILD_HG_SITE,           /* 场地与庭景 */
    BUILD_HG_COUNT
} BuildHouseGroup;

typedef enum {
    BUILD_BG_SEAT_TABLE = 0, /* 坐具与桌案 */
    BUILD_BG_RESTING,        /* 卧具与起居 */
    BUILD_BG_LIGHT_FIRE,     /* 灯火与取暖 */
    BUILD_BG_DECOR,          /* 装饰陈设 */
    BUILD_BG_WORK_YARD,      /* 工坊与园牧 */
    BUILD_BG_COUNT
} BuildBuyGroup;

typedef enum {
    BUILD_NAV_AXIS, BUILD_NAV_ZOOM, BUILD_NAV_PAN, BUILD_NAV_CAMERA, BUILD_NAV_PROJECTION, BUILD_NAV_COUNT
} BuildNavTool;

typedef struct {
    BuildIcon icon;
    const char *label;
    const char *key;
    bool active;
    int cmd;
    const char *sprite;
} BuildRailItem;

typedef struct {
    UiRect safe,top,left,right,dock,toggle,status,inspector,radar,map,nav[BUILD_NAV_COUNT];
    BuildRailItem edit_tools[10];
    int edit_count;
    float unit;
} BuildHud;
typedef struct { int work,new_claims;QlcgCivCost cost; } BuildQuote;
typedef struct { bool pending;int cx,cz;float x,z; } BuildFlagMove;
typedef enum { BUILD_COMMUNITY_CENTER, BUILD_MAIN_FLAG, BUILD_CARAVAN_SITE } BuildSiteKind;
typedef struct {
    int cx,cz,part,start_cx,start_cz;
    float x,z,start_x,start_z;
    uint32_t revision;
    bool area;
} BuildRemoval;
typedef struct {
    MacroWorld *world;
    RegionData *region;
    const TerritoryFaction *faction;
    char flag_uid[17];
    BuildSiteKind site_kind;
    uint32_t site_seed;
    bool from_atlas,instant_conversion,confirm_lot;
    int dialog,block,convert_food,convert_materials,confirm_lot_energy;
    BuildQuote quote;
    BuildFlagMove flag_move;
    BuildRemoval removal;
    QlcgCivEconomySnapshot stock;
    int flag_page,flag_choice,tent_choice,dispatch_food,donation_choice;
    uint32_t housing_resident;
    int housing_row,housing_doll_row;
    int cx,cz,flag_cx,flag_cz,mode,action,model,moving,filter,pack,lot_type,crop,prop,rooms;
    QlcgParcel parcel;
    int plan,lot_filter,lot_purpose,plan_tool,plan_x,plan_z,plan_last_x,plan_last_z;
    bool plan_drag,plan_map,plan_pan,plan_pan_tool,plan_fit,plan_assign;
    float plan_scale,plan_min_scale,plan_map_x,plan_map_z,plan_assign_scroll;
    int plan_pan_x,plan_pan_y;
    int purpose,road_style,road_tool,road_points,road_redo_points,road_head,road_price;
    RoadPoint path[ROAD_CONTROLS];
    int width,depth,start_cx,start_cz,move_cx,move_cz;
    bool moving_plant;
    BuildSurface surface;
    struct {bool active,hit,selection,roof,foundation,frame_top,room_floor;int cx,cz,host,slot,column,row,replace;float height;} mount_pick;
    const uint8_t *(*hidden_parts)(int cx,int cz,int count,uint32_t *revision);
    QlcgBuildingAppearance copy_appearance;
    QlcgPartPlanting copy_planting[QLCG_PART_PLANTINGS];
    uint8_t copy_planting_count;
    PropInstance plant;
    int season,brush_tool,material,day,view;
    uint32_t seed;
    bool grid,foundation,foundation_level,square,compact,manual_yaw,has_start;
    bool ui_pointer,catalog_thumb,catalog_moved;
    int catalog_drag;
    float catalog_scroll,catalog_drag_y;
    int ui_slider;
    float fx,fz,yaw,pitch,distance,angle,brush,strength,start_x,start_z,copy_scale;
    uint32_t energy_revision;
    uint32_t work_revision;
    int energy_cx,energy_cz,anchor_cx,anchor_cz,lot_energy,lot_sockets,work_total,work_left,wall_segments;
    bool energy_cached;
    float eye[3],forward[3],right[3],up[3],focal;
    int last_x,last_y,press_x,press_y;
    bool area_drag,styles,painting;
    float paint_x,paint_z;
    double last_time,entered_ms;
    char message[160];
} BuildEditor;
extern BuildEditor build;
MacroWorld *build_flag_home(void);
void flag_actions_draw(UiContext *ui);
void flag_history_close(void);
void flag_actions_key(unsigned key);
void flag_governance_open(MacroWorld *home);
void flag_governance_close(void);
void flag_governance_key(unsigned key);
void flag_governance_draw(UiContext *ui,MacroWorld *home);
void flag_warehouse_open(void);
void flag_warehouse_draw(UiContext *ui);
void flag_warehouse_key(unsigned key);
bool flag_warehouse_pointer_down(UiContext *ui);
void flag_warehouse_pointer_cancel(void);
bool flag_warehouse_dragging(void);
typedef struct {
    int cx,cz;
    MacroWorld *owner;
    int local_x,local_z;
    bool with_lot,with_claim,claimed,with_purpose;
    int purpose;
    QlcgWaterTarget water;
    int water_previous;
    uint32_t work_revision;
    QlcgLotEntry *saved;
    ChdLotSnapshot *ground;
} BuildTile;
typedef struct { BuildTile *tiles;int count,capacity;bool moves_flag,moves_road,changes_parcel;int road_head,road_price,cx,cz;QlcgParcel selection,edited_parcel;BuildFlagMove flag_move;
    bool changes_roof;QlcgBuildingAppearance roof_finishes;
} BuildAction;
bool build_flags_leader(void);
bool build_change_purpose(int cx,int cz,int purpose);
bool build_zone_locked(const QlcgCivTerritory *territory);
void build_plan_cells(int x0,int z0,int x1,int z1,bool line);
void build_plan_flush(void);
void build_plan_map_draw(UiContext *ui,const BuildHud *hud,bool canvas);
bool build_plan_input(UiContext *ui,bool hit,int cx,int cz);
bool build_plan_box(int *x0,int *z0,int *x1,int *z1);
void build_plan_cancel(void);
uint32_t build_purpose_color(int purpose,unsigned alpha);
void build_road_set_tool(int tool);
void build_road_history(bool redo);
void build_road_cancel_pointer(void);
const RoadNetwork *build_road_network(const MacroWorld *home);
bool build_road_pointer(UiContext *ui,bool hit,double wx,double wz,float radius);
bool build_road_point(double wx,double wz,bool finish);
bool build_road_cursor(double wx,double wz,RoadPoint *a,RoadPoint *b,bool *valid);
bool build_road_finish(void);
double build_road_length(void);
void build_road_clear(void);
bool build_road_prepare(MacroWorld *owner,RoadNetwork **next,int *price);
void build_road_lines(void (*line)(RoadPoint,RoadPoint,int,void *),void *context);
void build_road_refresh(void);
bool build_flag_target(int cx,int cz);
void build_plan_flag_move(int cx,int cz,float x,float z);
bool build_capture(BuildAction *a,int cx,int cz,bool lot,bool ground);
MacroWorld *build_material_owner(void);
bool build_change_claim(int cx,int cz,bool claimed);
bool build_change_water(MacroWorld *owner,const QlcgWaterTarget *target,bool claimed);
BuildQuote build_plan_quote(void);
bool build_session_accept(bool instant);
bool build_session_revert(void);
void build_dialog_open(int dialog);
void build_dialog_accept(bool instant);
void build_dialog_draw(UiContext *ui);
bool build_make_template(QlcgLot *out,int pack,uint32_t seed,int turn,int rooms);
void build_discard(BuildAction *a,bool rollback);
void build_remember(BuildAction a);
bool build_roof_finish(int material,QlcgSurfaceFinish finish,uint8_t depth);
void build_forget(void);
void build_stroke_end(void);
bool build_contains(int cx,int cz);
RegionData *build_chunk(int cx,int cz);
float build_ghost_base(int cx,int cz,const QlcgSettlementPart *part,const QlcgSettlementPart *host,
                       float base,float slope[2]);
const PropInstance *build_pick_plant(int cx,int cz,float x,float z);
bool build_plant_click(int cx,int cz,float x,float z);
bool build_edit_planting(int cx,int cz,float x,float z,const float *eye,const float *direction);
bool build_landscape(int cx,int cz,float x,float z);
QlcgParcel build_parcel_at(int cx,int cz,float x,float z);
QlcgParcel build_preset_size(int pack,uint32_t seed,int turn);
QlcgParcel build_footprint(double wx,double wz);
bool build_parcel_change(QlcgParcel rect,const QlcgParcel *old);
int build_parcel_purpose(QlcgParcel parcel);
bool build_parcel_place_check(QlcgParcel parcel,const QlcgParcel *old);
bool build_parcel_move_check(QlcgParcel parcel);
bool build_parcel_check(QlcgParcel rect,const QlcgParcel *old);
bool build_can_manage_parcel(void);
bool build_move_parcel(QlcgParcel to);
bool build_assign_parcel(uint32_t resident);
bool build_parcel_hit(int cx,int cz,float x,float z);
bool build_part_belongs(const QlcgLot *lot,int cx,int cz,int index);
bool build_part_pickable(const QlcgLot *lot,int cx,int cz,int index);
bool build_parcel_selected(void);
bool build_can_open_parcel(void);
bool build_open_parcel(void);
int build_parcel_energy(QlcgParcel parcel,int *sockets);
QlcgParcel build_confirmation_parcel(void);
QlcgParcel build_active_bounds(void);
void build_clip_brush(ChdLotBrush *brush,int cx,int cz);
const QlcgLot *build_lot(void);
int build_tent_upgrade_target(void);
void build_upgrade_tent(void);
void build_back(void);
void build_mode(int mode);
void build_enter_planning(void);
void build_saved_return(void);
void build_grab_parcel(void);
void build_history(bool redo);
void build_rotate(void);
bool build_line_tool(int cx,int cz,float x,float z);
int build_frame_target(unsigned cm[4],int *index);
bool build_frame_step(int axis,int direction);
bool build_foundation_lift(int delta);
void build_foundation_level_set(bool enabled);
int build_wall_steps(int cx,int cz,float x,float z,float *step_x,float *step_z);
void build_remove_area(int cx,int cz,float x,float z);
void build_confirm_removal(void);
void build_target_cell(int *cx,int *cz,float *x,float *z);
bool build_preview(int cx,int cz,float x,float z,QlcgSettlementPart *out);
void build_click(int cx,int cz,float x,float z,bool twice);
BuildHud build_hud_layout(UiContext *ui);
void build_draw_status(UiContext *ui,UiRect box,float unit);
void build_icon(UiContext *ui,BuildIcon icon,float x,float y,float size,uint32_t ink);
void build_set_action(int action);
float build_font(UiContext *ui,float size,float height);
void build_text(UiContext *ui,UiRect box,float size,bool bold,bool centered,const char *label,uint32_t ink);
void build_panel(UiContext *ui,UiRect box,QlToken fill);
bool build_button(UiContext *ui,UiRect box,const char *label,BuildIcon icon,bool on);
bool build_slider(UiContext *ui,UiRect box,int id,float *value,float min,float max);
static inline bool build_hit(const UiContext *ui,UiRect r) {return ui_hit(ui,r.x,r.y,r.w,r.h);}
static inline bool build_over(const UiContext *ui,UiRect r) {return ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h);}
static inline bool build_can_edit_surface(void) {return build.mode==BUILD_HOUSE || build.mode==BUILD_BUY;}
void build_camera(UiContext *ui,bool canvas);
void build_scene(UiContext *ui,const BuildHud *hud,bool canvas);
bool build_project(UiContext *ui,float x,float y,float z,float *sx,float *sy);
void build_preview_release(void);
void build_thumbnail(UiContext *ui,UiRect box,int kind,int value,int land,const QlcgParcel *parcel);
bool build_material_thumbnail(UiContext *ui,UiRect box,QlcgSavedMaterial preset,uint32_t rgb);
void build_thumbnail_release(UiContext *ui);
bool build_candidate(int cx,int cz);
bool build_plan_lot(int cx,int cz,QlcgLot *next);
static inline bool build_surface_tool(void) {return build.action==B_ITEM_EDIT;}
void build_surface_tool_set(void);
const char *build_material_label(int material);
bool build_surface_select(int cx,int cz,int part,int source);
void build_surface_pick(const float origin[3],const float direction[3],float limit);
float build_part_ray(const RegionData *chunk,const QlcgLot *lot,int index,const float origin[3],
                     const float direction[3],float limit,int *source);
int build_pick_lot_part(const QlcgLot *lot,int cx,int cz,float x,float z);
const QlcgSettlementPart *build_surface_selected(void);
void build_surface_step(int step);
void build_surface_stage(int material,uint32_t color,bool dye);
QlcgMaterialControls build_surface_controls(void);
void build_surface_adjust(QlcgMaterialControls controls);
void build_surface_use_material(unsigned index);
bool build_surface_save_material(void);
bool build_surface_commit(bool reset);
bool build_set_primary_entrance(int part);
BuildSurfaceHud build_surface_layout(UiContext *ui,const BuildHud *hud);
void build_surface_draw(UiContext *ui,const BuildSurfaceHud *floating);
MacroWorld *build_water_at(double x,double z,QlcgWaterTarget *target);
#endif
