#include "../legacy_items.h"

const QlcgBuildingSocket qlcg_item_stone_lamp[] = {
    {.name="socket_light", .position={0, 1.2, 0}, .quaternion={0, 0, 0, 1}}
};

void qlcg_item_legacy_lamp(QlcgItemBuilder *builder) {
    const LpRgb stone = qlcg_material_lp_rgb(QLCG_BMAT_STONE), light = qlcg_material_lp_rgb(QLCG_BMAT_FIRE);
    qlcg_item_box(builder, 0, .10, 0, .28, .10, .28, QLCG_BMAT_STONE, stone);
    qlcg_item_box(builder, 0, .61, 0, .12, .42, .12, QLCG_BMAT_STONE, stone);
    qlcg_item_box(builder, 0, 1.22, 0, .20, .20, .20, QLCG_BMAT_FIRE, light);
    qlcg_item_box(builder, 0, 1.48, 0, .32, .07, .32, QLCG_BMAT_STONE, stone);
}