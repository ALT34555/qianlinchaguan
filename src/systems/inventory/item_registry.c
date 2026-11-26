#include "item_registry.h"
#include "core/binary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "builtin_items.inc"

typedef struct {
    InventoryItemInfo info;
    char id[INV_ID_BYTES], name[128], help[128], stock[64];
    InventoryModelBox boxes[INV_MODEL_BOXES];
} RegisteredItem;

static RegisteredItem *extensions[INV_ITEM_COUNT - INV_BUILTIN_END];
static int item_end = INV_BUILTIN_END;
static int max_width = INV_MAX_W, max_height = INV_MAX_H;

int inventory_item_end(void) { return item_end; }

const InventoryItemInfo *inventory_item_info(InventoryItem item) {
    if (item <= INV_ITEM_NONE || (int)item >= item_end) return NULL;
    if (item < INV_BUILTIN_END) return &builtin_items[item];
    return &extensions[item - INV_BUILTIN_END]->info;
}

InventoryItem inventory_item_find(const char *id) {
    if (id) for (int i = 1; i < item_end; ++i)
        if (!strcmp(inventory_item_info((InventoryItem)i)->id, id)) return (InventoryItem)i;
    return INV_ITEM_NONE;
}

void inventory_item_max_footprint(int *width, int *height) {
    *width = max_width;
    *height = max_height;
}

static void include_footprint(const InventoryItemInfo *d) {
    if (d->width > max_width) max_width = d->width;
    if (d->height > max_height) max_height = d->height;
}

static bool valid_id(const char *id) {
    if (!id || strlen(id) >= INV_ID_BYTES || !strncmp(id, "core:", 5)) return false;
    const char *colon = strchr(id, ':');
    if (!colon || colon == id || !colon[1]) return false;
    for (const char *c = id; *c; ++c)
        if (c != colon && !((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') ||
                            *c == '_' || *c == '.' || *c == '-')) return false;
    return true;
}

static bool valid_text(const char *text, size_t capacity) {
    return text && text[0] && strlen(text) < capacity && qlcg_utf8_valid(text, strlen(text));
}

static bool valid_model(const InventoryModel *model) {
    if (model->base <= INV_ITEM_NONE || model->base >= INV_BUILTIN_END ||
        model->box_count > INV_MODEL_BOXES || (model->box_count && !model->boxes)) return false;
    for (int j = 0; j < 3; ++j) {
        if (!isfinite(model->grip[j]) || fabsf(model->grip[j]) > 64) return false;
        for (unsigned i = 0; i < model->box_count; ++i) {
            const InventoryModelBox *b = &model->boxes[i];
            if (!isfinite(b->center[j]) || fabsf(b->center[j]) > 64 ||
                !(b->size[j] > 0 && b->size[j] <= 64) ||
                !(b->color[j] >= 0 && b->color[j] <= 1)) return false;
        }
    }
    return true;
}

InventoryItem inventory_item_register(const InventoryItemInfo *d) {
    if (!d || item_end == INV_ITEM_COUNT || !valid_id(d->id) || inventory_item_find(d->id) ||
        !d->width || d->width > INV_MAX_W || !d->height || d->height > INV_MAX_H ||
        !d->stack_limit || !d->weight_g || (unsigned)d->category >= INV_CATEGORY_COUNT ||
        d->slots >> INV_SLOT_COUNT || d->hooks > 3 || d->pack_width > INV_MAX_W ||
        d->pack_height > INV_MAX_H || !!d->pack_width != !!d->pack_height ||
        !!d->pack_width != !!(d->slots & (1u << INV_SLOT_PACK)) ||
        !valid_model(&d->model)) return INV_ITEM_NONE;

    RegisteredItem *r;
    if (!valid_text(d->name_key, sizeof(r->name)) ||
        (d->help_key && !valid_text(d->help_key, sizeof(r->help))) ||
        (d->stock_id && !valid_text(d->stock_id, sizeof(r->stock)))) return INV_ITEM_NONE;
    r = calloc(1, sizeof(*r));
    if (!r) return INV_ITEM_NONE;
    r->info = *d;
    r->info.id = strcpy(r->id, d->id);
    r->info.name_key = strcpy(r->name, d->name_key);
    if (d->help_key) r->info.help_key = strcpy(r->help, d->help_key);
    if (d->stock_id) r->info.stock_id = strcpy(r->stock, d->stock_id);
    if (d->model.box_count) memcpy(r->boxes, d->model.boxes, d->model.box_count * sizeof(*r->boxes));
    r->info.model.boxes = r->boxes;
    extensions[item_end - INV_BUILTIN_END] = r;
    include_footprint(d);
    return (InventoryItem)item_end++;
}

void inventory_items_reset(void) {
    max_width = max_height = 0;
    for (int i = 1; i < INV_BUILTIN_END; ++i) include_footprint(&builtin_items[i]);
    while (item_end > INV_BUILTIN_END) {
        int index = --item_end - INV_BUILTIN_END;
        free(extensions[index]);
        extensions[index] = NULL;
    }
}
