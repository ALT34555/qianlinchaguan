#ifndef QLCG_BUILD_WORKSPACE_H
#define QLCG_BUILD_WORKSPACE_H

#include "build_internal.h"

typedef struct {
    BuildStage stage;
    int house_group,buy_group,parcel_filter;
    BuildShellMode shell_mode;
    BuildRoomMode room_mode;
    BuildRoomRef room;
    BuildFloorMode floor_mode;
    int floor,orbit_view;
    bool show_zone_overlay,show_parcel_badges,radar_collapsed,radar_dragging;
    float ortho_pitch,orbit_height,eye_fov;
    char search[64];
} BuildWorkspace;

extern BuildWorkspace workspace;

void build_workspace_reset(void);
void build_workspace_draw_panels(UiContext *ui,const BuildHud *hud,bool surface_active);
void build_nav_cancel(void);
bool build_nav_pointer_down(UiContext *ui);
void build_nav_input(UiContext *ui,const BuildHud *hud);
void build_radar_reset(void);
void build_radar_draw(UiContext *ui,UiRect box,float unit);
void build_plan_switch(int plan);
void build_workspace_sync(void);
void build_workspace_toggle_map(void);

typedef struct {
    int kind,value;
    const char *name;
    int land,model;
    const QlcgParcel *parcel;
} BuildCard;

enum { BUILD_CARD_PAGE_MAX=16*5 };
typedef struct {
    UiRect body;
    int columns;
    float width,height,gap;
} BuildCatalogGrid;

BuildCatalogGrid build_catalog_grid(const BuildHud *hud);
UiRect build_catalog_tile(const BuildCatalogGrid *grid,int index,float scroll);
void build_catalog_page(BuildCard *cards,int start,int visible,int *count);
bool build_card_selected(BuildCard card);
void build_choose_card(BuildCard card);
const char *build_style_name(int style);
int build_template_price(int pack,int rooms);
void build_catalog_scroll(UiContext *ui,UiRect body,UiRect track,float total,float unit,
                          int target,float *offset);
void build_assignment_rows(UiContext *ui,UiRect area,float unit);

void build_layers_reset(void);
void build_layers_prepare(void);
void build_room_toggle(void);
void build_room_exit(void);
void build_workspace_history(bool redo);
bool build_room_cell(int cx,int cz);
bool build_room_pick(const float origin[3],const float dir[3],float limit,BuildRoomRef *ref);
bool build_room_enter(BuildRoomRef ref);
bool build_room_floor_hit(const float origin[3],const float dir[3],float *wx,float *wz);
float build_room_floor_y(void);
void build_room_moved(int cx,int cz,const QlcgSettlementPart *frame);
void build_cycle_shell(void);
const uint8_t *build_layers_hidden(int cx,int cz,int count,uint32_t *revision);
int build_layers_highest(void);
void build_layers_pick_top(const float origin[3],const float dir[3],float nearest,float *wx,float *wz);
bool build_is_roof_model(int model);
float build_nav_layout(BuildHud *hud, UiRect column);
void build_nav_draw(UiContext *ui, const BuildHud *hud);
bool build_nav_over(const UiContext *ui, const BuildHud *hud);

void build_nav_reset(void);
float build_nav_pitch(void);
int build_nav_preset(void);
void build_nav_set_preset(int view);
void build_nav_zoom(float factor);
bool build_workspace_switch_stage(BuildStage target);
bool build_workspace_button(UiContext *ui, UiRect box, const char *label, BuildIcon icon, bool active, bool primary);
void build_workspace_panel(UiContext *ui, UiRect box, QlToken fill, bool accent_top);
void build_workspace_draw_rail_item(UiContext *ui, UiRect r, const BuildRailItem *item, bool hover, float u);
void build_workspace_text(UiContext *ui, UiRect box, float size, bool bold, int align, const char *text, uint32_t ink);
float build_workspace_font(UiContext *ui, float size, float height);

#endif
