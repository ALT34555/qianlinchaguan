#include "item_registry.h"
#include "platform/platform.h"
#include "systems/world/model/model_json.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char *const categories[] = {"packs","clothing","accessories","tools","materials"};
static const char *const slots[] = {
    "pack","head","body","hands","legs","feet","accessory_1","accessory_2","accessory_3",
    "main_hand","off_hand","tool_1","body_hook_1","body_hook_2","body_hook_3","leg_hook_2","leg_hook_3"
};

static const char *const damage_types[] = {"blunt","slash","pierce","cleave"};

static int named(const JsVal *v, const char *const *names, int count) {
    const char *name = qlcg_js_str(v, "");
    for (int i = 0; i < count; ++i) if (!strcmp(name, names[i])) return i;
    return -1;
}

static uint32_t integer(const JsVal *v, const char *key, uint32_t max, bool required, bool *ok) {
    const JsVal *field = qlcg_js_get(v, key);
    if (!field && !required) return 0;
    if (!field || field->type != JS_NUM || !(field->num >= 0 && field->num <= max) ||
        floor(field->num) != field->num) { *ok = false; return 0; }
    return (uint32_t)field->num;
}

static int signed_int(const JsVal *v, const char *key, int min, int max, bool *ok) {
    const JsVal *field = qlcg_js_get(v, key);
    if (!field) return 0;
    if (field->type != JS_NUM || !(field->num >= min && field->num <= max) ||
        floor(field->num) != field->num) { *ok = false; return 0; }
    return (int)field->num;
}

static float positive_float(const JsVal *v, const char *key, float max, bool *ok) {
    const JsVal *field = qlcg_js_get(v, key);
    if (!field) return 0;
    if (field->type != JS_NUM || !isfinite(field->num) || field->num < 0 || field->num > max) {
        *ok = false;
        return 0;
    }
    return (float)field->num;
}

static bool vector(const JsVal *v, float dst[3]) {
    if (!v || v->type != JS_ARR || v->count != 3) return false;
    for (int i = 0; i < 3; ++i) {
        const JsVal *n = v->items[i];
        if (n->type != JS_NUM || !isfinite(n->num) || fabs(n->num) > 64) return false;
        dst[i] = (float)n->num;
    }
    return true;
}

static bool read_model(const JsVal *v, InventoryModel *model, InventoryModelBox *boxes) {
    InventoryItem base = inventory_item_find(qlcg_js_str(qlcg_js_get(v, "base"), NULL));
    if (!base || base >= INV_BUILTIN_END) return false;
    *model = inventory_item_info(base)->model;
    const JsVal *grip = qlcg_js_get(v, "grip"), *list = qlcg_js_get(v, "boxes");
    if (grip && !vector(grip, model->grip)) return false;
    if (!list) return true;
    if (list->type != JS_ARR || list->count < 1 || list->count > INV_MODEL_BOXES) return false;
    model->boxes = boxes;
    model->box_count = (unsigned)list->count;
    for (int i = 0; i < list->count; ++i) {
        const JsVal *b = list->items[i];
        if (!vector(qlcg_js_get(b, "center"), boxes[i].center) ||
            !vector(qlcg_js_get(b, "size"), boxes[i].size) ||
            !vector(qlcg_js_get(b, "color"), boxes[i].color)) return false;
    }
    return true;
}

static bool register_json(const JsVal *v) {
    if (!v || v->type != JS_OBJ || !qlcg_js_unique_keys(v)) return false;
    InventoryItemInfo d = {0};
    InventoryModelBox boxes[INV_MODEL_BOXES];
    d.id = qlcg_js_str(qlcg_js_get(v, "id"), NULL);
    d.name_key = qlcg_js_str(qlcg_js_get(v, "name"), NULL);
    d.help_key = qlcg_js_str(qlcg_js_get(v, "help"), NULL);
    d.stock_id = qlcg_js_str(qlcg_js_get(v, "stock_id"), NULL);
    bool ok = true;
    d.width = (uint8_t)integer(v, "width", INV_MAX_W, true, &ok);
    d.height = (uint8_t)integer(v, "height", INV_MAX_H, true, &ok);
    d.stack_limit = (uint8_t)integer(v, "stack_limit", UINT8_MAX, true, &ok);
    d.weight_g = integer(v, "weight_g", UINT32_MAX, true, &ok);
    d.durability = (uint8_t)integer(v, "durability", UINT8_MAX, false, &ok);
    const JsVal *indestructible = qlcg_js_get(v, "indestructible");
    if (indestructible) {
        if (indestructible->type != JS_BOOL) return false;
        d.indestructible = indestructible->bval != 0;
    }
    d.pack_width = (uint8_t)integer(v, "pack_width", INV_MAX_W, false, &ok);
    d.pack_height = (uint8_t)integer(v, "pack_height", INV_MAX_H, false, &ok);
    d.hooks = (uint8_t)integer(v, "hooks", 3, false, &ok);
    d.food = (uint8_t)integer(v, "food", UINT8_MAX, false, &ok);
    d.materials = (uint8_t)integer(v, "materials", UINT8_MAX, false, &ok);
    d.energy = (uint8_t)integer(v, "energy", UINT8_MAX, false, &ok);
    d.attack_power = (uint8_t)integer(v, "attack_power", UINT8_MAX, false, &ok);
    d.attack_cooldown_ms = (uint16_t)integer(v, "attack_cooldown_ms", 10000, false, &ok);
    d.attack_reach_m = positive_float(v, "attack_reach_m", 16.f, &ok);
    const JsVal *dmg = qlcg_js_get(v, "damage_type");
    if (dmg) {
        int kind = named(dmg, damage_types, 4);
        if (kind < 0) ok = false;
        else d.damage_type = (uint8_t)kind;
    }
    d.armor_rating = (uint8_t)integer(v, "armor_rating", 100, false, &ok);
    d.armor_pen = (uint8_t)integer(v, "armor_pen", 100, false, &ok);
    d.warmth = (int8_t)signed_int(v, "warmth", -30, 30, &ok);
    d.food_satiety = (uint16_t)integer(v, "food_satiety", 1000, false, &ok);
    const JsVal *category = qlcg_js_get(v, "category"), *list = qlcg_js_get(v, "slots");
    d.category = category ? (InventoryCategory)named(category, categories, INV_CATEGORY_COUNT) : INV_CATEGORY_MATERIALS;
    if (!list) d.slots = (1u << INV_SLOT_MAIN_HAND) | (1u << INV_SLOT_OFF_HAND);
    else {
        if (list->type != JS_ARR) return false;
        for (int i = 0; i < list->count; ++i) {
            int slot = named(list->items[i], slots, INV_SLOT_COUNT);
            if (slot < 0) return false;
            d.slots |= 1u << slot;
        }
    }
    return ok && read_model(qlcg_js_get(v, "model"), &d.model, boxes) && inventory_item_register(&d);
}

bool inventory_item_load_file(const char *path) {
    if (!path) return false;
    JsVal *v = qlcg_js_load(path, NULL);
    bool ok = register_json(v);
    qlcg_js_free(v);
    return ok;
}

static int compare_names(const void *a, const void *b) { return strcmp(a, b); }

void inventory_items_load_dir(const char *path) {
    QlDirectory *dir = path ? qlcg_platform_dir_open(path) : NULL;
    if (!dir) return;
    char (*names)[1024] = NULL;
    size_t count = 0, capacity = 0;
    QlDirectoryEntry e;
    while (qlcg_platform_dir_next(dir, &e)) {
        size_t n = strlen(e.name);
        if (e.directory || n <= 5 || strcmp(e.name+n-5, ".json") || e.size > 262144) continue;
        if (count == capacity) {
            size_t grow = capacity ? capacity*2 : 8;
            void *more = realloc(names, grow * sizeof(*names));
            if (!more) break;
            names = more;
            capacity = grow;
        }
        strcpy(names[count++], e.name);
    }
    qlcg_platform_dir_close(dir);
    if (count) qsort(names, count, sizeof(*names), compare_names);
    for (size_t i = 0; i < count; ++i) {
        char file[2048];
        int n = snprintf(file, sizeof(file), "%s/%s", path, names[i]);
        if (n > 0 && (size_t)n < sizeof(file) && !inventory_item_load_file(file))
            fprintf(stderr, "[items] rejected %s\n", file);
    }
    free(names);
}
