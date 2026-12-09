#include "systems/model/buildings/items/item_geometry.h"

void qlcg_item_picket_fence(QlcgItemBuilder *builder) {
    const LpRgb wood = qlcg_material_lp_rgb(QLCG_BMAT_WOOD), bamboo = qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO);
    for (int i = -2; i <= 2; i++)
        qlcg_item_box(builder, i*.47, .52, 0, .045, .52, .05, QLCG_BMAT_BAMBOO, bamboo);
    for (int i = 1; i <= 2; i++)
        qlcg_item_box(builder, 0, i*.36, .04, 1, .055, .05, QLCG_BMAT_WOOD, wood);
}