#include "items.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "item_geometry.h"
#include "roofs/roof_mesh.h"
#include "../editor_buildings.h"

#include <systems/world/model/buildings/items/generated.inc>

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))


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
#include "table/table_lot.inc"
#include "roofs/roofs_lot.inc"
#include "fire_sources/torch_lot.inc"
#include "fences/fences_lot.inc"
#include "walls/walls_lot.inc"
#include "platforms/platforms_lot.inc"
#include "stairs/stairs_lot.inc"
#include "doors/doors_lot.inc"
#include "gardening/gardening_lot.inc"
};
#undef ITEM
#undef ITEM_TYPED

enum {
    HAND_PILLAR_DARK_TIMBER = QLCG_BUILDING_ITEM_GENERATED_BASE + COUNT(shared_items),
    HAND_PILLAR_BLUE_BRICK,
    HAND_PILLAR_CUT_STONE,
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

#define ROOF_FRAME(shape,key,label) {.handle=HAND_PILLAR_END+shape-1,.category=QLCG_ITEM_FRAME,.subtype=QLCG_ITEM_ROOF_FRAME, \
    .model={.id=key,.name=label,.unit_id=key,.pack="lot",.kind=QLCG_BUILDING_ITEM,.material_price=6, \
    .plot_size={7,2.075f,5},.bounds_min={-3.5f,-.475f,-2.5f},.bounds_max={3.5f,1.6f,2.5f}}}
static QlcgBuildingItem roof_frames[]={
    ROOF_FRAME(ROOF_SHED,"item_frame_roof_shed","屋顶框架"),
    ROOF_FRAME(ROOF_GABLE,"item_frame_roof_gable","屋顶框架"),
    ROOF_FRAME(ROOF_PYRAMID,"item_frame_roof_pyramid","屋顶框架"),
    ROOF_FRAME(ROOF_FLAT,"item_frame_roof_flat","平面屋顶")
};
#undef ROOF_FRAME
static LpGeometry roof_frame_meshes[COUNT(roof_frames)];
static QlcgRoofRun shelter_surface;
static unsigned shelter_first;
enum { ORNAMENT_BASE=HAND_PILLAR_END+COUNT(roof_frames) };
#define ORNAMENT(i,key,label,role,off,nv,ni,w,h,d,span,nspan) \
    {.handle=ORNAMENT_BASE+i,.category=QLCG_ITEM_ROOF_DECOR,.offset=off,.vertices=nv,.indices=ni, \
    .model={.id=key,.name=label,.unit_id=key,.pack="lot",.kind=QLCG_BUILDING_ITEM,.material_price=1, \
    .geometry=ornament_meshes+i,.plot_size={2*w,h,2*d},.bounds_min={-w,0,-d},.bounds_max={w,h,d}, \
    .material_spans=ornament_spans+span,.material_span_count=nspan}}
#include "roofs/ornaments.inc"
#undef ORNAMENT

bool qlcg_building_item_in_ornament_pack(int handle) {
    return (unsigned)(handle-ORNAMENT_BASE)<COUNT(ornaments);
}

int qlcg_roof_ornament_role(int handle) {
    if(qlcg_building_item_in_ornament_pack(handle)) return ornament_roles[handle-ORNAMENT_BASE];
    unsigned i=(unsigned)(handle-QLCG_BUILDING_ITEM_GENERATED_BASE);
    if(i>=COUNT(shared_items)) return 0;
    return shared_items[i].roof_role?shared_items[i].roof_role:existing_roof_roles[i];
}

static QlcgRoofSpec default_roof(int handle) {
    uint8_t shape=(uint8_t)(handle-HAND_PILLAR_END+1);
    return (QlcgRoofSpec){.width=600,.height=shape==ROOF_FLAT?20:200,.depth=400,.eave=50,.shape=shape};
}

_Static_assert(HAND_PILLAR_END <= UINT16_MAX, "pillar handles");
_Static_assert(COUNT(pillar_items)==COUNT(pillar_profiles), "pillar profiles");

#include "ground_items.inc"
#include "adaptive_items.inc"
_Static_assert(FLOOR_BASE+COUNT(floor_tiles)<=QLCG_BUILDING_ITEM_FIXED_LIMIT,"fixed item handles overlap manors");

static const struct { int handle,material; } roof_styles[]={
    {HAND_BAMBOO_SHELTER,QLCG_BMAT_BAMBOO},
#include "roofs/tile_materials.inc"
#include <systems/world/model/buildings/items/roofs/farmstead_tile_materials.inc>
};

int qlcg_roof_tile_material(int style) {
    int base=qlcg_building_item_card_handle(style);
    for(int i=0;i<COUNT(roof_styles);i++)
        if(roof_styles[i].handle==base) return roof_styles[i].material;
    return -1;
}

#include "item_release.inc"
_Static_assert(COUNT(lab_only_items)==COUNT(shared_items),"item release catalog");

bool qlcg_building_item_lab_only(int handle) {
    qlcg_building_item_fit_info(handle,&handle,NULL,NULL,NULL);
    unsigned index=(unsigned)(handle-QLCG_BUILDING_ITEM_GENERATED_BASE);
    return index<COUNT(lab_only_items) && lab_only_items[index];
}

int qlcg_roof_tile_style(int material) {
    int best=-1,level=INT_MAX;
    for(int i=0;i<COUNT(roof_styles);i++) if(roof_styles[i].material==material) {
        int handle=roof_styles[i].handle;
#ifndef QLCG_TERRITORY_LAB
        if(qlcg_building_item_lab_only(handle)) continue;
#endif
        int unlock=handle<QLCG_BUILDING_ITEM_GENERATED_BASE?0:item_unlock_levels[handle-QLCG_BUILDING_ITEM_GENERATED_BASE];
        if(unlock<level) {best=handle;level=unlock;}
    }
    return best;
}

static const QlcgBuildingItem *raw_item(int handle) {
    if (handle < QLCG_BUILDING_ITEM_BASE) return NULL;
    if (handle >= FITTED_HANDLE_BASE) {
        FittedItem *fit=fitted_at(handle);
        return fit?&fit->item:NULL;
    }
    if (handle >= QLCG_BUILDING_ITEM_FIXED_LIMIT) return NULL;
    if (handle < QLCG_BUILDING_ITEM_GENERATED_BASE) return &handmade_items[handle - QLCG_BUILDING_ITEM_BASE];
    const unsigned index = (unsigned)(handle - QLCG_BUILDING_ITEM_GENERATED_BASE);
    if (index < COUNT(shared_items)) return &shared_items[index];
    if (handle >= HAND_PILLAR_DARK_TIMBER && handle < HAND_PILLAR_END) return &pillar_items[handle-HAND_PILLAR_DARK_TIMBER];
    if ((unsigned)(handle-HAND_PILLAR_END)<COUNT(roof_frames)) return roof_frames+(handle-HAND_PILLAR_END);
    if ((unsigned)(handle-ORNAMENT_BASE)<COUNT(ornaments)) return ornaments+(handle-ORNAMENT_BASE);
    if ((unsigned)(handle-FOUNDATION_BASE)<COUNT(foundations)) return foundations+(handle-FOUNDATION_BASE);
    if ((unsigned)(handle-FLOOR_BASE)<COUNT(floor_tiles)) return floor_tiles+(handle-FLOOR_BASE);
    return NULL;
}

const QlcgBuildingItem *qlcg_building_item_from_handle(int handle) {
#ifndef QLCG_TERRITORY_LAB
    if(qlcg_building_item_lab_only(handle)) return NULL;
#endif
    return raw_item(handle);
}

int qlcg_building_item_count(void) {
    int total=FLOOR_BASE + COUNT(floor_tiles) - QLCG_BUILDING_ITEM_BASE;
#ifndef QLCG_TERRITORY_LAB
    total-=COUNT(shared_items)-COUNT(released_item_indices);
#endif
    return total;
}

const QlcgBuildingItem *qlcg_building_item_at(int index) {
    if ((unsigned)index >= (unsigned)qlcg_building_item_count()) return NULL;
    int handle=QLCG_BUILDING_ITEM_BASE+index;
#ifndef QLCG_TERRITORY_LAB
    if(handle>=QLCG_BUILDING_ITEM_GENERATED_BASE) {
        int i=handle-QLCG_BUILDING_ITEM_GENERATED_BASE;
        if(i<COUNT(released_item_indices)) handle=QLCG_BUILDING_ITEM_GENERATED_BASE+released_item_indices[i];
        else handle+=COUNT(shared_items)-COUNT(released_item_indices);
    }
#endif
    return raw_item(handle);
}

static const uint16_t item_name_order[]={
#include <systems/world/model/buildings/items/item_lookup.inc>
};
#ifdef QLCG_TERRITORY_LAB
_Static_assert(COUNT(item_name_order)==HAND_PILLAR_END-QLCG_BUILDING_ITEM_BASE,"item name index");
#else
_Static_assert(COUNT(item_name_order)+COUNT(shared_items)-COUNT(released_item_indices)==HAND_PILLAR_END-QLCG_BUILDING_ITEM_BASE,"released item name index");
#endif

const QlcgBuildingItem *qlcg_building_item_find(const char *id) {
    if (!id || strncmp(id,"item_",5)) return NULL;
    if(!strncmp(id,"item_foundation_",16))
        for(int i=0;i<COUNT(foundations);i++) if(!strcmp(id,foundations[i].model.id)) return foundations+i;
    if(!strncmp(id,"item_floor_tile_",16))
        for(int i=0;i<COUNT(floor_tiles);i++) if(!strcmp(id,floor_tiles[i].model.id)) return floor_tiles+i;
    if(!strncmp(id,"item_frame_roof_",16))
        for(int i=0;i<COUNT(roof_frames);i++) if(!strcmp(id,roof_frames[i].model.id)) return roof_frames+i;
    if(!strncmp(id,"item_roofdecor_",15)) {
        int lo=0,hi=COUNT(ornaments);
        while(lo<hi) {
            int m=lo+(hi-lo)/2,order=strcmp(id,ornaments[m].model.id);
            if(!order) return ornaments+m;
            if(order<0) hi=m;else lo=m+1;
        }
        return NULL;
    }
    int first=0,end=COUNT(item_name_order);
    while (first<end) {
        int mid=first+(end-first)/2;
        const QlcgBuildingItem *item=raw_item(item_name_order[mid]);
        int order=strcmp(id,item->model.id);
        if (!order) return item;
        if (order<0) end=mid;
        else first=mid+1;
    }
    return NULL;
}

int qlcg_building_item_handle(const char *id) {
    const QlcgBuildingItem *item = qlcg_building_item_find(id);
    return item ? item->handle : -1;
}

bool qlcg_building_item_handmade(const QlcgBuildingItem *item) {
    return item && ((item->handle>=QLCG_BUILDING_ITEM_BASE && item->handle<QLCG_BUILDING_ITEM_GENERATED_BASE) ||
        (item->handle>=HAND_PILLAR_DARK_TIMBER && item->handle<HAND_PILLAR_END+COUNT(roof_frames)) ||
        (item->handle>=FOUNDATION_BASE && item->handle<FLOOR_BASE+COUNT(floor_tiles)));
}

#include <systems/world/model/buildings/items/pillars/wall_styles.inc>
#include "roof_frames.inc"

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
    if(qlcg_building_item_in_ornament_pack(item->handle)) return true;
    unsigned index=(unsigned)(item->handle-QLCG_BUILDING_ITEM_GENERATED_BASE);
    return index<COUNT(item_unlock_levels) && level>=item_unlock_levels[index];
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
    for(int i=0;i<COUNT(foundations);i++)
        if(!foundations[i].model.geometry) build_ground_mesh(foundations+i,foundation_meshes+i,i,&default_foundation);
    for(int i=0;i<COUNT(floor_tiles);i++)
        if(!floor_tiles[i].model.geometry) build_ground_mesh(floor_tiles+i,floor_meshes+i,i,NULL);
    for(int i=0;i<COUNT(roof_frames);i++) {
        QlcgBuildingItem *item=roof_frames+i;
        if(item->model.geometry) continue;
        QlcgRoofSpec spec=default_roof(item->handle);
        QlcgItemBuilder builder={0};
        double anchor[3];
        qlcg_lp_init(&builder.mesh);
        if(qlcg_roof_bounds(&spec,item->subtype,&item->model,anchor) && qlcg_roof_mesh(&spec,item->subtype,item,&builder))
            qlcg_lp_build(&builder.mesh,roof_frame_meshes+i);
        qlcg_lp_free(&builder.mesh);
        if(!roof_frame_meshes[i].index_count) {free(builder.spans);continue;}
        item->model.geometry=roof_frame_meshes+i;
        item->model.material_spans=builder.spans;item->model.material_span_count=builder.count;
    }
    for (int i = 0; i < COUNT(handmade_items)+COUNT(pillar_items); i++) {
        bool pillar=i>=COUNT(handmade_items);
        int index=pillar?i-COUNT(handmade_items):i;
        QlcgBuildingItem *item=pillar?&pillar_items[index]:&handmade_items[index];
        LpGeometry *geometry=pillar?&pillar_meshes[index]:&handmade_meshes[index];
        if (item->model.geometry) continue;
        QlcgItemBuilder builder = {0};
        qlcg_lp_init(&builder.mesh);
        switch (item->category) {
        case QLCG_ITEM_WALL: qlcg_item_coping_wall(&builder); break;
        case QLCG_ITEM_FENCE: qlcg_item_picket_fence(&builder); break;
        case QLCG_ITEM_DOOR: qlcg_item_lintel_gateway(&builder); break;
        case QLCG_ITEM_TABLE: qlcg_item_pedestal_table(&builder); break;
        case QLCG_ITEM_ROOF: shelter_first=qlcg_item_lot_bamboo_shelter(&builder); break;
        case QLCG_ITEM_SEAT: qlcg_item_slatback_chair(&builder); break;
        case QLCG_ITEM_GARDEN: qlcg_item_flowerpot(&builder); break;
        case QLCG_ITEM_FIRE: qlcg_item_torch(&builder); break;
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
        if(item->category==QLCG_ITEM_ROOF && (unsigned)geometry->triangle_count>shelter_first) {
            shelter_surface=QLCG_ROOF_RUN(shelter_first,(unsigned)geometry->triangle_count-shelter_first,QLCG_BMAT_BAMBOO);
            geometry->roof_runs=&shelter_surface;geometry->roof_run_count=1;
        }
        item->model.material_spans = builder.spans;
        item->model.material_span_count = builder.count;
    }
}

void qlcg_building_items_free(void) {
    fitted_meshes_free();
    for(int i=0;i<COUNT(foundations)+COUNT(floor_tiles);i++) {
        bool foundation=i<COUNT(foundations);
        int index=foundation?i:i-COUNT(foundations);
        QlcgBuildingModel *model=foundation?&foundations[index].model:&floor_tiles[index].model;
        qlcg_lp_geometry_free(foundation?foundation_meshes+index:floor_meshes+index);
        free((void *)model->material_spans);
        model->geometry=NULL;model->material_spans=NULL;model->material_span_count=0;
    }
    for(int i=0;i<COUNT(roof_frames);i++) {
        QlcgBuildingModel *m=&roof_frames[i].model;
        qlcg_lp_geometry_free(roof_frame_meshes+i);free((void *)m->material_spans);
        m->geometry=NULL;m->material_spans=NULL;m->material_span_count=0;
    }
    for (int i = 0; i < COUNT(item_meshes); i++) qlcg_lp_geometry_free(&item_meshes[i]);
    for(int i=0;i<COUNT(ornament_meshes);i++) qlcg_lp_geometry_free(ornament_meshes+i);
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
