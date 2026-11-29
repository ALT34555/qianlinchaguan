#include "../legacy_items.h"

void qlcg_item_legacy_gate(QlcgItemBuilder *builder, int id) {
    const LpRgb wood = qlcg_material_lp_rgb(QLCG_BMAT_WOOD), bamboo = qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO);
    float rx = id == HAND_GATE ? 1 : 2, height = id == HAND_GATE ? 1.8f : 2.15f;
    for (int i = -1; i <= 1; i += 2)
        qlcg_item_box(builder, i*(rx - .13), height*.5, 0, .12, height*.5, .14, QLCG_BMAT_WOOD, wood);
    qlcg_item_box(builder, 0, height - .08, 0, rx, .08, .19, QLCG_BMAT_BAMBOO, bamboo);
}