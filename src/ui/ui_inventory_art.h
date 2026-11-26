#ifndef QLCG_UI_INVENTORY_ART_H
#define QLCG_UI_INVENTORY_ART_H

#include "systems/inventory/item_registry.h"
#include "ui_core.h"

typedef enum {
    UI_INV_ART_NORMAL,
    UI_INV_ART_GHOST,
    UI_INV_ART_LANDSCAPE,
    UI_INV_ART_COUNT
} UiInventoryArt;

GLuint ui_inventory_art_texture(UiContext *ui, InventoryItem item, UiInventoryArt variant);
void ui_inventory_art_release(void);

#endif
