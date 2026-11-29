#include "../legacy_items.h"

void qlcg_item_lot_tea_cup(QlcgItemBuilder *builder) {
    qlcg_item_prism(builder,(double[]){0,0,0},.045,.045,0,.065,8,QLCG_BMAT_CERAMIC,qlcg_material_lp_rgb(QLCG_BMAT_CERAMIC));
}