#ifndef QLCG_PANEL_INVENTORY_H
#define QLCG_PANEL_INVENTORY_H

#include "systems/inventory/inventory.h"

struct UiContext;

typedef struct {
    bool open, catalog, selected, dragging, regrab, discard_confirm, press_pending;
    bool pack_page, show_pack, magnified, from_menu, turn, quick, pointer_owned, menu_open;
    float slide;
    float menu_x, menu_y, menu_w, menu_h;
    int grid_page;
    InventoryCategory category;
    InventoryItem catalog_item;
    InventoryPosition source;
    int start_x, start_y;
    int error;
} InventoryUi;

void game_inventory_toggle(void);
void game_inventory_quick_toggle(void);
bool game_inventory_modal(void);
bool game_inventory_over_ui(struct UiContext *ui);
void game_inventory_rotate(void);
bool game_inventory_pointer_down(struct UiContext *ui);
void game_inventory_pointer_cancel(void);
void game_inventory_panel(struct UiContext *ui);
void game_inventory_fabric(struct UiContext *ui, float x, float y, float w, float h, float u);
void game_inventory_section(struct UiContext *ui, float x, float y, float width, float u, const char *name);
bool game_inventory_action_btn(struct UiContext *ui, float x, float y, float w, float h,
                               const char *name, float px, bool active, bool danger);
float game_inventory_durability_bar_raw(struct UiContext *ui, const InventoryItemInfo *info, unsigned wear,
                                        float x, float y, float w, float h, float u);
void game_inventory_art_rot(struct UiContext *ui, InventoryItem item, float x, float y, float w, float h,
                            bool ghost, bool rotated);

#endif
