#include "systems/model/buildings/items/item_geometry.h"

unsigned qlcg_item_lot_bamboo_shelter(QlcgItemBuilder *builder) {
    const LpRgb bamboo = qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            qlcg_item_box(builder, i*1.20, 1.0, .40 + j*1.07, .061, 1, .061, QLCG_BMAT_BAMBOO, bamboo);
    unsigned first=(unsigned)builder->mesh.count;
    qlcg_item_cone(builder, (double[]){0, 1.98, .40}, 1.42, 1.30, .50, 4, QLCG_BMAT_BAMBOO, bamboo);
    return first;
}
