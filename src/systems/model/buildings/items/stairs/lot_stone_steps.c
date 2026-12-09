#include "systems/model/buildings/items/item_geometry.h"

void qlcg_item_lot_stone_steps(QlcgItemBuilder *builder) {
    const LpRgb stone = qlcg_material_lp_rgb(QLCG_BMAT_STONE);
    for(int i=1;i<=3;i++)
        qlcg_item_box(builder,0,.10*i,.667*(2-i),1,.10*i,.3335,QLCG_BMAT_STONE,stone);
}