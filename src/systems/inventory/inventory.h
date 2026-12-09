#ifndef QLCG_INVENTORY_H
#define QLCG_INVENTORY_H

#include "item_registry.h"
enum {
    INV_GRID_PACK = -2, INV_GRID_POCKET = -1,
    INV_POCKET_W = 5, INV_POCKET_H = 8, INV_DEFAULT_CAPACITY_G = 30000,
    INV_POCKET_CELLS = INV_POCKET_W*INV_POCKET_H,
    INV_GRID_CELLS = INV_POCKET_CELLS + INV_MAX_W*INV_MAX_H,
    INV_CELL_COUNT = INV_SLOT_COUNT + INV_GRID_CELLS,
    INV_WEAR_POINT = 256
};

typedef enum { INV_SCOPE_NONE, INV_SCOPE_SELF, INV_SCOPE_FACTION, INV_SCOPE_ALL, INV_SCOPE_COUNT } InventoryScope;

typedef struct {
    InventoryScope unlimited_weight, no_wear;
} InventoryRules;

typedef struct {
    uint8_t equipped[INV_SLOT_COUNT];
    uint8_t pocket[INV_POCKET_H][INV_POCKET_W];
    uint8_t pack[INV_MAX_H][INV_MAX_W];
    uint8_t pocket_extra[INV_POCKET_H][INV_POCKET_W];
    uint8_t pack_extra[INV_MAX_H][INV_MAX_W];
    uint32_t capacity_g;
    uint8_t rotated[(INV_GRID_CELLS+7)/8];
    uint16_t wear[INV_CELL_COUNT];
    uint8_t auto_eat[(INV_CELL_COUNT+7)/8];
} Inventory;

typedef struct { int x, y, slot; } InventoryPosition;
typedef struct { int width, height; } InventorySize;

InventorySize inventory_footprint(const InventoryItemInfo *info, bool rotated);
bool inventory_anchor_rotated(const Inventory *inv, InventoryPosition anchor);
unsigned inventory_anchor_wear(const Inventory *inv, InventoryPosition anchor);
bool inventory_anchor_auto_eat(const Inventory *inv, InventoryPosition anchor);
bool inventory_set_auto_eat(Inventory *inv, InventoryPosition position, bool enabled);
unsigned inventory_wear_limit(const InventoryItemInfo *info);
bool inventory_equipment_works(const Inventory *inv, InventorySlot slot);
InventorySlot inventory_active_slot(const Inventory *inv, InventoryItem item);
void inventory_wear_equipped(Inventory *inv, InventorySlot slot, unsigned wear);

typedef struct { int count; InventoryPosition first; } InventoryChoice;
void inventory_choices(const Inventory *inv,InventoryChoice choices[INV_ITEM_COUNT]);
unsigned inventory_quantity(const Inventory *inv, InventoryPosition position);
uint64_t inventory_weight_g(const Inventory *inv);
uint32_t inventory_capacity_g(const Inventory *inv);
bool inventory_overloaded(const Inventory *inv);
bool inventory_scope_applies(InventoryScope scope, bool self, bool own_faction);
bool inventory_movement_blocked(const Inventory *inv, InventoryScope scope, bool self, bool own_faction);
bool inventory_grid_destination(const Inventory *inv, int grid, InventoryPosition from, InventoryPosition *out);
bool inventory_grid_destination_turned(const Inventory *inv, int grid, InventoryPosition from, bool turn,
                                       InventoryPosition *out);
void inventory_reset(Inventory *inv);
bool inventory_has_items(const Inventory *inv);
bool inventory_has_auto_eat(const Inventory *inv);
void inventory_seed_survival(Inventory *inv);
void inventory_grid_dimensions(const Inventory *inv, int grid, int *width, int *height);
InventoryItem inventory_grid_item(const Inventory *inv, int grid, int x, int y);
bool inventory_slot_enabled(const Inventory *inv, InventorySlot slot);
InventoryItem inventory_equipped(const Inventory *inv, InventorySlot slot);
bool inventory_has_equipped(const Inventory *inv, InventoryItem item);
InventoryItem inventory_at(const Inventory *inv, InventoryPosition *position);
bool inventory_validate(const Inventory *inv);
bool inventory_add(Inventory *inv, InventoryItem item);
bool inventory_add_at(Inventory *inv, InventoryItem item, InventoryPosition to, bool rotated);
unsigned inventory_add_count(Inventory *inv, InventoryItem item, unsigned count);
unsigned inventory_add_worn(Inventory *inv, InventoryItem item, unsigned count, uint16_t wear);
unsigned inventory_take_stack(Inventory *inv, InventoryPosition position, unsigned max_count,
                              InventoryItem *out_item, uint16_t *out_wear);
bool inventory_move(Inventory *inv, InventoryPosition from, InventoryPosition to);
bool inventory_move_turned(Inventory *inv, InventoryPosition from, InventoryPosition to, bool turn);
bool inventory_discard(Inventory *inv, InventoryPosition position);
bool inventory_transfer_one(Inventory *source, InventoryPosition position, Inventory *destination);
bool inventory_craft_torch(Inventory *inv);
bool inventory_sort_grid(Inventory *inv, int grid);

#endif
