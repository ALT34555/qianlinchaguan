#include "items.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "legacy_items.h"
#include "../editor_buildings.h"

#include "generated.inc"

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
#include "roof_frames.inc"

_Static_assert(COUNT(shared_items) == COUNT(item_unlock_levels), "item unlock levels");
_Static_assert(QLCG_BUILDING_ITEM_GENERATED_BASE + COUNT(shared_items) <= UINT16_MAX, "item handles");
_Static_assert(HAND_TORCH - QLCG_BUILDING_ITEM_BASE + 1 == QLCG_BUILDING_ITEM_HAND_COUNT, "handmade item count");

#define ITEM_TYPED(number, type, style, key, label, price, x, y, z, z0, hooks, count) \
    [number-QLCG_BUILDING_ITEM_BASE] = {.handle=number, .category=QLCG_ITEM_##type, .subtype=QLCG_ITEM_##style, \
        .model={.id=key, .name=label, .unit_id=key, .pack="lot", .kind=QLCG_BUILDING_ITEM, .material_price=price, \
        .bounds_min={-x, 0, z0}, .bounds_max={x, y, z}, .sockets=hooks, .socket_count=count}},
#define ITEM(number, type, ...) ITEM_TYPED(number, type, NONE, __VA_ARGS__)

static LpGeometry handmade_meshes[QLCG_BUILDING_ITEM_HAND_COUNT];
static QlcgBuildingItem handmade_items[QLCG_BUILDING_ITEM_HAND_COUNT] = {
#include "seating/chair_lot.inc"
#include "seating/stool_lot.inc"
#include "table/table_lot.inc"
#include "decorating/table_decor_lot.inc"
#include "roofs/roofs_lot.inc"
#include "fire_sources/torch_lot.inc"
#include "fences/fences_lot.inc"
#include "walls/walls_lot.inc"
#include "platforms/platforms_lot.inc"
#include "stairs/stairs_lot.inc"
#include "lighting/floor_lamp_lot.inc"
#include "doors/doors_lot.inc"
#include "gardening/gardening_lot.inc"
};
#undef ITEM
#undef ITEM_TYPED

enum {
    HAND_PILLAR_DARK_TIMBER = ROOF_FRAME_PRIVATE_BASE + COUNT(roof_frame_specs) - 1,
    HAND_PILLAR_TIMBER,
    HAND_PILLAR_RAMMED_EARTH,
    HAND_PILLAR_BLUE_BRICK,
    HAND_PILLAR_CLAY_BRICK,
    HAND_PILLAR_CUT_STONE,
    HAND_PILLAR_TILED_PLASTER,
    HAND_PILLAR_BAMBOO,
    HAND_PILLAR_INDIGO_TIMBER,
    HAND_PILLAR_END
};

#include "pillars/profiles.inc"

#define ITEM(number, type, key, label, price, x, y, z, z0, hooks, count) \
    [number-HAND_PILLAR_DARK_TIMBER] = {.handle=number, .category=QLCG_ITEM_##type, \
        .model={.id=key, .name=label, .unit_id=key, .pack="lot", .kind=QLCG_BUILDING_ITEM, .material_price=price, \
        .bounds_min={-x, 0, z0}, .bounds_max={x, y, z}, .sockets=hooks, .socket_count=count, \
        .collider_data=(const BuildingCollider[]){{0,0,(float)(x),(float)(z),0,(float)(y),false}}, .collider_count=1}},
static QlcgBuildingItem pillar_items[] = {
#include "pillars/pillars_lot.inc"
};
#undef ITEM
static LpGeometry pillar_meshes[COUNT(pillar_items)];

_Static_assert(HAND_PILLAR_END <= UINT16_MAX, "pillar handles");
_Static_assert(COUNT(pillar_items)==COUNT(pillar_profiles), "pillar profiles");

#include "adaptive_items.inc"

const QlcgBuildingItem *qlcg_building_item_from_handle(int handle) {
    if (handle < QLCG_BUILDING_ITEM_BASE) return NULL;
    if (handle >= FITTED_HANDLE_BASE) {
        FittedItem *fit=fitted_at(handle);
        return fit?&fit->item:NULL;
    }
    if (handle < QLCG_BUILDING_ITEM_GENERATED_BASE) return &handmade_items[handle - QLCG_BUILDING_ITEM_BASE];
    const unsigned index = (unsigned)(handle - QLCG_BUILDING_ITEM_GENERATED_BASE);
    if (index < COUNT(shared_items)) return &shared_items[index];
    if (handle >= HAND_PILLAR_DARK_TIMBER && handle < HAND_PILLAR_END) return &pillar_items[handle-HAND_PILLAR_DARK_TIMBER];
    return roof_frame_from_handle(handle);
}

int qlcg_building_item_count(void) {
    return COUNT(handmade_items) + COUNT(shared_items) + COUNT(pillar_items);
}

const QlcgBuildingItem *qlcg_building_item_at(int index) {
    if ((unsigned)index >= (unsigned)qlcg_building_item_count()) return NULL;
    if (index < COUNT(handmade_items)) return &handmade_items[index];
    index-=COUNT(handmade_items);
    if (index < COUNT(shared_items)) return &shared_items[index];
    return &pillar_items[index-COUNT(shared_items)];
}

const QlcgBuildingItem *qlcg_building_item_find(const char *id) {
    if (id && !strncmp(id,"item_",5)) {
        for (int i = 0; i < qlcg_building_item_count(); i++) {
            const QlcgBuildingItem *item = qlcg_building_item_at(i);
            if (!strcmp(item->model.id, id)) return item;
        }
    }
    return NULL;
}

int qlcg_building_item_handle(const char *id) {
    const QlcgBuildingItem *item = qlcg_building_item_find(id);
    return item ? item->handle : -1;
}

bool qlcg_building_item_handmade(const QlcgBuildingItem *item) {
    return item && ((item->handle>=QLCG_BUILDING_ITEM_BASE && item->handle<QLCG_BUILDING_ITEM_GENERATED_BASE) ||
        (item->handle>=HAND_PILLAR_DARK_TIMBER && item->handle<HAND_PILLAR_END));
}

#include "pillars/wall_styles.inc"

const char *qlcg_building_item_socket(const QlcgBuildingItem *item) {
    if (!item || item->mount_width <= 0) return NULL;
    switch (item->category) {
    case QLCG_ITEM_DOOR: return "socket_door";
    case QLCG_ITEM_WINDOW: return "socket_window";
    case QLCG_ITEM_ROOF: return "socket_roof";
    default: return NULL;
    }
}

bool qlcg_building_item_allows_hearth(int handle) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(handle);
    return !item || (item->subtype!=QLCG_ITEM_TORCH && item->category!=QLCG_ITEM_WORKBENCH);
}

bool qlcg_building_item_available(const QlcgBuildingItem *item, int level) {
    if (!item) return false;
    int basis;
    if (qlcg_building_item_fit_info(item->handle,&basis,NULL,NULL,NULL))
        return qlcg_building_item_available(qlcg_building_item_from_handle(basis),level);
    if (qlcg_building_item_handmade(item)) return true;
    unsigned index=(unsigned)item->handle-QLCG_BUILDING_ITEM_GENERATED_BASE;
    return index<COUNT(item_unlock_levels) ? level>=item_unlock_levels[index] : roof_frame_available(item->handle,level);
}

float qlcg_building_item_next_scale(int handle, float current) {
    if (handle < QLCG_BUILDING_ITEM_GENERATED_BASE) return 0;
    unsigned index = (unsigned)(handle - QLCG_BUILDING_ITEM_GENERATED_BASE);
    unsigned first = 0;
    /* 从摆放或复制时的当前尺寸继续。 */
    for (int i = 0; i < COUNT(item_scale_steps) - 1; ++i) {
        if (item_scale_steps[i][0] < index) continue;
        if (item_scale_steps[i][0] > index) break;
        unsigned step = item_scale_steps[i][1];
        if (!first) first = step;
        if ((float)step > current * 1000.f + .5f) return step / 1000.f;
    }
    return first / 1000.f;
}

static void build_platform(QlcgItemBuilder *builder) {
    const LpRgb wood = qlcg_material_lp_rgb(QLCG_BMAT_WOOD),
                plank = qlcg_material_lp_rgb_shade(QLCG_BMAT_WOOD, 1.12f);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            qlcg_item_box(builder, i*.82, .27, j*.82, .085, .27, .085, QLCG_BMAT_WOOD, wood);
    for (int i = 0; i < 8; i++)
        qlcg_item_box(builder, -.875+i*.25, .55, 0, .122, .05, 1, QLCG_BMAT_WOOD, plank);
}

void qlcg_building_items_init(void) {
    for (int i = 0; i < COUNT(handmade_items)+COUNT(pillar_items); i++) {
        bool pillar=i>=COUNT(handmade_items);
        int index=pillar?i-COUNT(handmade_items):i;
        QlcgBuildingItem *item=pillar?&pillar_items[index]:&handmade_items[index];
        LpGeometry *geometry=pillar?&pillar_meshes[index]:&handmade_meshes[index];
        if (item->model.geometry) continue;
        QlcgItemBuilder builder = {0};
        qlcg_lp_init(&builder.mesh);
        switch (item->category) {
        case QLCG_ITEM_WALL: qlcg_item_legacy_wall(&builder, item->handle); break;
        case QLCG_ITEM_FENCE: qlcg_item_legacy_fence(&builder, item->handle); break;
        case QLCG_ITEM_DOOR: qlcg_item_legacy_gate(&builder, item->handle); break;
        case QLCG_ITEM_TABLE: qlcg_item_lot_table(&builder, item->handle); break;
        case QLCG_ITEM_DECORATING: qlcg_item_lot_tea_cup(&builder); break;
        case QLCG_ITEM_ROOF: qlcg_item_lot_bamboo_shelter(&builder); break;
        case QLCG_ITEM_SEAT: qlcg_item_legacy_seating(&builder, item->handle); break;
        case QLCG_ITEM_GARDEN: qlcg_item_legacy_pot(&builder); break;
        case QLCG_ITEM_FIRE: qlcg_item_torch(&builder); break;
        case QLCG_ITEM_LIGHT: qlcg_item_legacy_lamp(&builder); break;
        case QLCG_ITEM_PLATFORM: build_platform(&builder); break;
        case QLCG_ITEM_STAIRS: qlcg_item_lot_stone_steps(&builder); break;
        case QLCG_ITEM_PILLAR: pillar_mesh(&builder,index,item->model.bounds_max[1]); break;
        default: break;
        }
        if (!builder.failed) qlcg_lp_build(&builder.mesh, geometry);
        qlcg_lp_free(&builder.mesh);
        if (!geometry->index_count) {
            free(builder.spans);
            continue;
        }
        item->model.geometry = geometry;
        item->model.material_spans = builder.spans;
        item->model.material_span_count = builder.count;
    }
}

void qlcg_building_items_free(void) {
    fitted_meshes_free();
    roof_frames_free();
    for (int i = 0; i < COUNT(item_meshes); i++) qlcg_lp_geometry_free(&item_meshes[i]);
    for (int i = 0; i < COUNT(handmade_items)+COUNT(pillar_items); i++) {
        bool pillar=i>=COUNT(handmade_items);
        int index=pillar?i-COUNT(handmade_items):i;
        QlcgBuildingItem *item=pillar?&pillar_items[index]:&handmade_items[index];
        qlcg_lp_geometry_free(pillar?&pillar_meshes[index]:&handmade_meshes[index]);
        item->model.geometry = NULL;
        free((void *)item->model.material_spans);
        item->model.material_spans = NULL;
        item->model.material_span_count = 0;
    }
}
