#ifndef QLCG_ITEM_REGISTRY_H
#define QLCG_ITEM_REGISTRY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    INV_ITEM_NONE,
    INV_ITEM_SMALL_PACK, INV_ITEM_MEDIUM_PACK, INV_ITEM_LARGE_PACK,
    INV_ITEM_HEADLAMP, INV_ITEM_LIFE_VEST, INV_ITEM_WITHERING_GLOVES,
    INV_ITEM_SPEED_PANTS, INV_ITEM_TOOL_BELT, INV_ITEM_SPRING_SHOES,
    INV_ITEM_WINGS, INV_ITEM_STARGAZING_GLASSES, INV_ITEM_NIGHT_VISION_GLASSES,
    INV_ITEM_AQUATIC_RING,
    INV_ITEM_HOE, INV_ITEM_SHOVEL, INV_ITEM_AXE, INV_ITEM_PICKAXE,
    INV_ITEM_SICKLE, INV_ITEM_LONGSWORD, INV_ITEM_SHORTSWORD, INV_ITEM_KNIFE,
    INV_ITEM_SOIL, INV_ITEM_WOOD, INV_ITEM_STONE, INV_ITEM_FIBER, INV_ITEM_SAPLING,
    INV_ITEM_MACHETE, INV_ITEM_SPEAR, INV_ITEM_HALBERD,
    INV_ITEM_GRAIN, INV_ITEM_PRODUCE,
    INV_ITEM_COAL, INV_ITEM_COPPER_ORE, INV_ITEM_IRON_ORE, INV_ITEM_TORCH, INV_ITEM_FLAG, INV_ITEM_STEEL, INV_ITEM_OIL, INV_ITEM_TIGER_TALLY, INV_ITEM_SCEPTER,
    INV_BUILTIN_END, INV_ITEM_COUNT = 256
} InventoryItem;

typedef enum {
    INV_SLOT_PACK, INV_SLOT_HEAD, INV_SLOT_BODY, INV_SLOT_HANDS,
    INV_SLOT_LEGS, INV_SLOT_FEET, INV_SLOT_ACCESSORY_1, INV_SLOT_ACCESSORY_2,
    INV_SLOT_ACCESSORY_3, INV_SLOT_MAIN_HAND, INV_SLOT_OFF_HAND,
    INV_SLOT_TOOL_1, INV_SLOT_BODY_HOOK_1, INV_SLOT_BODY_HOOK_2, INV_SLOT_BODY_HOOK_3,
    INV_SLOT_LEG_HOOK_2, INV_SLOT_LEG_HOOK_3, INV_SLOT_COUNT
} InventorySlot;

typedef enum {
    INV_CATEGORY_PACKS, INV_CATEGORY_CLOTHING, INV_CATEGORY_ACCESSORIES,
    INV_CATEGORY_TOOLS, INV_CATEGORY_MATERIALS, INV_CATEGORY_COUNT
} InventoryCategory;

enum {
    INV_MAX_W = 18, INV_MAX_H = 28, INV_ID_BYTES = 64, INV_MODEL_BOXES = 16,
    CAVE_COAL_ENERGY = 8
};

typedef struct {
    float center[3], size[3], color[3];
} InventoryModelBox;

typedef struct {
    InventoryItem base;
    float grip[3];
    unsigned box_count;
    const InventoryModelBox *boxes;
} InventoryModel;

typedef enum {
    INV_DMG_BLUNT = 0, INV_DMG_SLASH = 1, INV_DMG_PIERCE = 2, INV_DMG_CLEAVE = 3
} InventoryDamageType;

typedef struct {
    const char *id, *name_key, *help_key;
    InventoryModel model;
    uint32_t weight_g;
    uint8_t width, height, stack_limit;
    uint8_t durability;
    bool indestructible;
    InventoryCategory category;
    uint32_t slots;
    uint8_t pack_width, pack_height, hooks;
    uint8_t food, materials, energy;
    const char *stock_id;
    uint8_t attack_power;
    uint16_t attack_cooldown_ms;
    float attack_reach_m;
    uint8_t damage_type, armor_rating, armor_pen;
    int8_t warmth;
    uint16_t food_satiety;
} InventoryItemInfo;

const InventoryItemInfo *inventory_item_info(InventoryItem item);
InventoryItem inventory_item_find(const char *id);
int inventory_item_end(void);
void inventory_item_max_footprint(int *width, int *height);
InventoryItem inventory_item_register(const InventoryItemInfo *definition);
bool inventory_item_load_file(const char *path);
void inventory_items_load_dir(const char *path);
void inventory_items_reset(void);

#endif
