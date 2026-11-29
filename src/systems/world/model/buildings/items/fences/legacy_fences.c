#include "../legacy_items.h"

void qlcg_item_legacy_fence(QlcgItemBuilder *builder, int id) {
    const LpRgb wood = qlcg_material_lp_rgb(QLCG_BMAT_WOOD), bamboo = qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO);
    if (id == HAND_TIMBER) {
        for (int i = -2; i <= 2; i++)
            qlcg_item_prism(builder, (double[]){i*.45, 0, 0}, .09, .11, 0, 1.1 + .06*(i & 1), 6, QLCG_BMAT_WOOD, wood);
        for (int i = 0; i < 2; i++)
            qlcg_item_box(builder, 0, .29 + i*.47, .064, 1, .064, .055, QLCG_BMAT_WOOD, wood);
        return;
    }
    for (int i = -2; i <= 2; i++)
        qlcg_item_box(builder, i*.47, .52, 0, .045, .52, .05, QLCG_BMAT_BAMBOO, bamboo);
    for (int i = 1; i <= 2; i++)
        qlcg_item_box(builder, 0, i*.36, .04, 1, .055, .05, QLCG_BMAT_WOOD, wood);
}