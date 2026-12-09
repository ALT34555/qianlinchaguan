#include "systems/model/buildings/items/item_geometry.h"
#include "core/config.h"

const QlcgBuildingSocket qlcg_item_wood_seat[] = {
    {.name="socket_seat_chair_01", .position={0, QLCG_DOLL_CHAIR_HEIGHT+.025, 0}, .quaternion={0, 0, 0, 1}}
};
void qlcg_item_slatback_chair(QlcgItemBuilder *builder) {
    const LpRgb wood=qlcg_material_lp_rgb(QLCG_BMAT_WOOD), bamboo=qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            qlcg_item_box(builder, i*.19, .20, j*.18, .025, .20, .025, QLCG_BMAT_WOOD, wood);
    qlcg_item_box(builder, 0, QLCG_DOLL_CHAIR_HEIGHT, 0, .23, .025, .22, QLCG_BMAT_BAMBOO, bamboo);
    qlcg_item_box(builder, 0, .62, -.18, .21, .20, .025, QLCG_BMAT_WOOD, wood);
}
