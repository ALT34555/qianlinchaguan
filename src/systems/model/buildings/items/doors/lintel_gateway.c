#include "systems/model/buildings/items/item_geometry.h"

void qlcg_item_lintel_gateway(QlcgItemBuilder *builder) {
    const LpRgb wood = qlcg_material_lp_rgb(QLCG_BMAT_WOOD), bamboo = qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO);
    const float rx=1.f, height=1.8f;
    for (int i = -1; i <= 1; i += 2)
        qlcg_item_box(builder, i*(rx - .13), height*.5, 0, .12, height*.5, .14, QLCG_BMAT_WOOD, wood);
    qlcg_item_box(builder, 0, height - .08, 0, rx, .08, .19, QLCG_BMAT_BAMBOO, bamboo);
}