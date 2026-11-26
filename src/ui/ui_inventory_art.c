#include "ui_inventory_art.h"
#include "platform/platform.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    GLuint texture;
    bool tried;
} InventoryTexture;

static InventoryTexture textures[INV_BUILTIN_END][UI_INV_ART_COUNT];
static const char *const IMAGE_DIRS[UI_INV_ART_COUNT] = {"", "ghost/", "landscape/"};

GLuint ui_inventory_art_texture(UiContext *ui, InventoryItem item, UiInventoryArt variant) {
    const InventoryItemInfo *info = inventory_item_info(item);
    if (!info || (unsigned)variant >= UI_INV_ART_COUNT) return 0;
    InventoryItem base = info->model.base;
    if (base <= INV_ITEM_NONE || base >= INV_BUILTIN_END) return 0;
    const InventoryItemInfo *art = inventory_item_info(base);
    if (!art) return 0;
    InventoryTexture *entry = &textures[base][variant];
    if (entry->tried) return entry->texture;

    entry->tried = true;
    char path[INV_ID_BYTES + 36];
    wchar_t wide[INV_ID_BYTES + 36];
    snprintf(path, sizeof(path), "content/assets/inventory/%s%s.png",
             IMAGE_DIRS[variant], art->id + sizeof("core:") - 1);
    if (qlcg_utf8_to_wide(path, wide, sizeof(wide) / sizeof(*wide))) {
        ui_flush(ui);
        ui_load_png_texture(wide, &entry->texture, NULL, NULL);
    }
    return entry->texture;
}

void ui_inventory_art_release(void) {
    for (int item = 1; item < INV_BUILTIN_END; ++item) {
        for (int variant = 0; variant < UI_INV_ART_COUNT; ++variant) {
            GLuint texture = textures[item][variant].texture;
            if (texture) qlcg_gl_delete_textures(1, &texture);
        }
    }
    memset(textures, 0, sizeof(textures));
}
