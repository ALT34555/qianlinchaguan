#ifndef QLCG_BUILD_INTERNAL_H
#define QLCG_BUILD_INTERNAL_H
#include "panel_build.h"
#include "app/app_state.h"
#include "systems/world/world_lot.h"
#include "systems/world/model/editor_buildings.h"
#include "systems/world/world_delta.h"
#include "systems/world/world_prop_edit.h"
#include "systems/world/world_claims.h"
#include "systems/world/world_settlement.h"
#include "systems/world/surface_stream.h"
enum { BUILD_MACRO,BUILD_TERRAIN,BUILD_HOUSE,BUILD_BUY };
enum { FLAG_EDIT,FLAG_ACTIONS,FLAG_DISPATCH,FLAG_STORES };
enum { BUILD_DIALOG_NONE,BUILD_DIALOG_CONFIRM,BUILD_DIALOG_CANCEL,BUILD_DIALOG_SHORT,BUILD_DIALOG_CONVERT };
enum { B_PLACE,B_MOVE,B_COPY,B_REMOVE,B_FLAG,B_SELECT,B_EXPAND,B_RELEASE,B_TEMPLATE };
typedef struct { int work,new_claims;QlcgCivCost cost; } BuildQuote;
typedef struct { bool pending;int cx,cz;float x,z; } BuildFlagMove;
typedef struct {
    MacroWorld *world;
    RegionData *region;
    const TerritoryFaction *faction;
    char flag_uid[17];
    bool from_atlas;
    int dialog,block,convert_food,convert_materials;
    BuildQuote quote;
    BuildFlagMove flag_move;
    QlcgCivEconomySnapshot stock;
    int flag_page,flag_choice,tent_choice,dispatch_food,donation_choice;
    int cx,cz,flag_cx,flag_cz,mode,action,model,moving,page,filter,pack,lot_type,crop,prop,rooms;
    int width,depth,start_cx,start_cz,move_cx,move_cz;
    bool moving_plant;
    PropInstance plant;
    int season,brush_tool,material,day,view;
    uint32_t seed;
    bool grid,foundation,square,compact,manual_yaw,has_start;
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
void flag_actions_key(unsigned key);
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
    bool with_lot,with_claim,claimed;
    uint32_t work_revision;
    QlcgLotEntry *saved;
    ChdLotSnapshot *ground;
} BuildTile;
typedef struct { BuildTile *tiles;int count,capacity;bool moves_flag;BuildFlagMove flag_move; } BuildAction;
bool build_flag_target(int cx,int cz);
void build_plan_flag_move(int cx,int cz,float x,float z);
bool build_capture(BuildAction *a,int cx,int cz,bool lot,bool ground);
MacroWorld *build_material_owner(void);
bool build_change_claim(int cx,int cz,bool claimed);
BuildQuote build_plan_quote(void);
bool build_session_accept(bool instant);
bool build_session_revert(void);
void build_dialog_open(int dialog);
void build_dialog_accept(bool instant);
void build_dialog_draw(UiContext *ui);
bool build_make_template(QlcgLot *out,int pack,uint32_t seed,int turn,int rooms);
void build_discard(BuildAction *a,bool rollback);
void build_remember(BuildAction a);
void build_forget(void);
void build_stroke_end(void);
bool build_contains(int cx,int cz);
RegionData *build_chunk(int cx,int cz);
const PropInstance *build_pick_plant(int cx,int cz,float x,float z);
bool build_plant_click(int cx,int cz,float x,float z);
bool build_landscape(int cx,int cz,float x,float z);
bool build_resize(int cx,int cz,int width,int depth);
bool build_area_available(int cx,int cz,int width,int depth);
const QlcgLot *build_lot(void);
int build_tent_upgrade_target(void);
void build_upgrade_tent(void);
void build_back(void);
void build_mode(int mode);
void build_history(bool redo);
void build_rotate(void);
bool build_line_tool(void);
int build_wall_steps(int cx,int cz,float x,float z,float *step_x,float *step_z);
void build_remove_area(int cx,int cz,float x,float z);
void build_target_cell(int *cx,int *cz,float *x,float *z);
bool build_preview(int cx,int cz,float x,float z,QlcgSettlementPart *out);
void build_click(int cx,int cz,float x,float z,bool twice);
void build_toolbar(UiContext *ui,float top,float bottom,float row);
void build_camera(UiContext *ui,bool canvas);
void build_scene(UiContext *ui,bool canvas);
void build_preview_release(void);
bool build_candidate(int cx,int cz);
#endif
