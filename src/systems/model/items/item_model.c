#include "item_model.h"
#include "systems/model/rocks/rock_def.h"
#include "systems/model/rocks/rock_material.h"
#include "systems/model/items/tools/torch.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static const float oak[3] = {.44f, .24f, .13f};
static const float leather[3] = {.26f, .13f, .082f};
static const float brass[3] = {.76f, .55f, .26f};
static const float iron[3] = {.48f, .53f, .54f};
static const float edge[3] = {.74f, .79f, .81f};
static LpGeometry held_torch;

void qlcg_item_model_pose(QlcgItemModelMesh *mesh, float x, float y, float z, float scale, float roll, float tilt) {
    memset(mesh->grip, 0, sizeof(mesh->grip));
    mesh->transform = (QlcgItemModelTransform){x, y, z, scale, cosf(roll), sinf(roll), tilt};
}

void qlcg_item_model_point(const QlcgItemModelTransform *pose, QlcgItemModelPoint p, float depth, float out[3]) {
    float x=pose->c*p.x-pose->s*p.y;
    float y=pose->s*p.x+pose->c*p.y;
    out[0]=pose->x+pose->scale*x;
    out[1]=pose->y+pose->scale*(y-depth*.25f);
    out[2]=pose->z+pose->scale*(depth+pose->tilt*y+x*.19f);
}

static void item_vertex(QlcgItemModelMesh *mesh, QlcgItemModelPoint p, float depth, const float color[3], float shade) {
    if (mesh->count == (int)(sizeof(mesh->vertices)/sizeof(mesh->vertices[0]))) return;
    QlcgItemModelVertex *v = mesh->vertices + mesh->count++;
    p.x -= mesh->grip[0];
    p.y -= mesh->grip[1];
    qlcg_item_model_point(&mesh->transform,p,depth-mesh->grip[2],v->position);
    for (int i = 0; i < 3; ++i) v->color[i] = color[i]*shade;
}

static void item_prism(QlcgItemModelMesh *mesh, const QlcgItemModelPoint *points, int count, float z, float width,
                       const float color[3]) {
    float front = z + width*.5f, back = z - width*.5f;
    for (int i = 1; i+1 < count; ++i) {
        item_vertex(mesh, points[0], front, color, 1.0f);
        item_vertex(mesh, points[i], front, color, 1.0f);
        item_vertex(mesh, points[i+1], front, color, 1.0f);
        item_vertex(mesh, points[0], back, color, .67f);
        item_vertex(mesh, points[i+1], back, color, .67f);
        item_vertex(mesh, points[i], back, color, .67f);
    }
    for (int i = 0; i < count; ++i) {
        QlcgItemModelPoint a = points[i], b = points[(i+1)%count];
        float shade = b.y > a.y ? .77f : .63f;
        item_vertex(mesh, a, front, color, shade); item_vertex(mesh, b, front, color, shade);
        item_vertex(mesh, a, back, color, shade); item_vertex(mesh, a, back, color, shade);
        item_vertex(mesh, b, front, color, shade); item_vertex(mesh, b, back, color, shade);
    }
}

static void item_box(QlcgItemModelMesh *mesh, float x, float y, float z, float width, float height, float depth,
                     const float color[3]) {
    float a = width*.5f, b = height*.5f;
    const QlcgItemModelPoint points[] = {{x-a,y-b},{x+a,y-b},{x+a,y+b},{x-a,y+b}};
    item_prism(mesh, points, 4, z, depth, color);
}

static void item_parcel(QlcgItemModelMesh *mesh, bool pack, const float material[3]) {
    float width = pack ? .34f : .245f;
    float height = pack ? .44f : .29f;
    float depth = pack ? .19f : .13f;
    const QlcgItemModelPoint parcel[]={{-width*.5f,0},{width*.5f,0},{width*.54f,height*.65f},
                              {width*.34f,height},{-width*.34f,height},{-width*.54f,height*.65f}};
    item_prism(mesh,parcel,6,0,depth,material);
    item_box(mesh,0,height*.54f,depth*.51f,width,.043f,.014f,oak);
    item_box(mesh,0,height*.54f,depth*.56f,.062f,.055f,.021f,brass);
}

#include "systems/model/items/equipments/parcel_builtin.inc"
#include "systems/model/items/equipments/tool_belt_worn.inc"

#include "systems/model/items/foods/parcel_builtin.inc"

#include "systems/model/items/materials/block_builtin.inc"
#include "systems/model/items/materials/fiber_builtin.inc"
#include "systems/model/items/materials/ore_builtin.inc"
#include "systems/model/items/materials/sapling_builtin.inc"
#include "systems/model/items/materials/stone_builtin.inc"

#include "systems/model/items/others/fist_builtin.inc"
#include "systems/model/items/others/flag_builtin.inc"

#include "systems/model/items/tools/handle_builtin.inc"
#include "systems/model/items/tools/axe_builtin.inc"
#include "systems/model/items/tools/hoe_builtin.inc"
#include "systems/model/items/tools/pickaxe_builtin.inc"
#include "systems/model/items/tools/shovel_builtin.inc"
#include "systems/model/items/tools/sickle_builtin.inc"
#include "systems/model/items/tools/torch_held.inc"

#include "systems/model/items/weapons/blade_builtin.inc"
#include "systems/model/items/weapons/machete_builtin.inc"
#include "systems/model/items/weapons/spear_builtin.inc"
#include "systems/model/items/weapons/halberd_builtin.inc"

static void builtin_model(QlcgItemModelMesh *mesh, InventoryItem item) {
    switch (item) {
    case INV_ITEM_NONE: item_fist(mesh); break;
    case INV_ITEM_FLAG: item_flag(mesh); break;
    case INV_ITEM_TORCH: item_torch_held(mesh); break;
    case INV_ITEM_HOE: item_hoe(mesh); break;
    case INV_ITEM_SHOVEL: item_shovel(mesh); break;
    case INV_ITEM_AXE: item_axe(mesh); break;
    case INV_ITEM_PICKAXE: item_pickaxe(mesh); break;
    case INV_ITEM_SICKLE: item_sickle(mesh); break;
    case INV_ITEM_MACHETE: item_machete(mesh); break;
    case INV_ITEM_SPEAR: item_spear(mesh); break;
    case INV_ITEM_HALBERD: item_halberd(mesh); break;
    case INV_ITEM_LONGSWORD:
    case INV_ITEM_SHORTSWORD:
    case INV_ITEM_KNIFE:
        item_blade(mesh, item);
        break;
    case INV_ITEM_SOIL:
    case INV_ITEM_WOOD:
        item_block(mesh, item);
        break;
    case INV_ITEM_STONE: item_stone(mesh); break;
    case INV_ITEM_FIBER: item_fiber(mesh); break;
    case INV_ITEM_SAPLING: item_sapling(mesh); break;
    case INV_ITEM_COAL:
    case INV_ITEM_COPPER_ORE:
    case INV_ITEM_IRON_ORE:
        item_ore(mesh, item);
        break;
    case INV_ITEM_GRAIN:
    case INV_ITEM_PRODUCE:
        item_food_parcel(mesh);
        break;
    default: {
        const InventoryItemInfo *info = inventory_item_info(item);
        if (!info) break;
        if (info->category <= INV_CATEGORY_ACCESSORIES)
            item_equipment_parcel(mesh, info->category);
        else
            item_parcel(mesh, false, leather);
        break;
    }
    }
}

void qlcg_item_model_build(QlcgItemModelMesh *mesh, InventoryItem item) {
    const InventoryItemInfo *info = inventory_item_info(item);
    if (!info) {
        builtin_model(mesh, INV_ITEM_NONE);
        return;
    }
    memcpy(mesh->grip, info->model.grip, sizeof(mesh->grip));
    if (!info->model.box_count) {
        builtin_model(mesh, info->model.base);
        return;
    }
    for (unsigned i = 0; i < info->model.box_count; i++) {
        const InventoryModelBox *box = info->model.boxes + i;
        item_box(mesh, box->center[0], box->center[1], box->center[2],
                 box->size[0], box->size[1], box->size[2], box->color);
    }
}

void qlcg_item_model_free(void) {
    qlcg_lp_geometry_free(&held_torch);
}
