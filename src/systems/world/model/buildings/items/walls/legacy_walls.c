#include "../legacy_items.h"

void qlcg_item_fitted_wall(QlcgItemBuilder *builder,int id,double width,double height) {
    const LpRgb stone = qlcg_material_lp_rgb(QLCG_BMAT_STONE);
    if(id==HAND_STONE_WALL) {
        qlcg_item_box(builder,0,height*.5,0,width*.5,height*.5,.20,QLCG_BMAT_STONE,stone);
        return;
    }
    qlcg_item_box(builder,0,(height-.17)*.5,0,width*.5,(height-.17)*.5,.17,
                  QLCG_BMAT_PLASTER,qlcg_material_lp_rgb(QLCG_BMAT_PLASTER));
    qlcg_item_box(builder,0,.13,0,width*.5,.13,.20,QLCG_BMAT_STONE,stone);
    qlcg_item_box(builder,0,height-.085,0,width*.5,.085,.26,QLCG_BMAT_TILE,qlcg_material_lp_rgb(QLCG_BMAT_TILE));
    for(int side=-1;side<=1;side+=2)
        qlcg_item_box(builder,side*(width*.5-.09),height*.5,0,.082,height*.5,.21,QLCG_BMAT_STONE,stone);
}

void qlcg_item_legacy_wall(QlcgItemBuilder *builder, int id) {
    const LpRgb stone = qlcg_material_lp_rgb(QLCG_BMAT_STONE);
    if (id == HAND_STONE_WALL) {
        qlcg_item_fitted_wall(builder,id,2,.90);
        return;
    }
    qlcg_item_box(builder, 0, .77, 0, 1, .77, .17, QLCG_BMAT_PLASTER, qlcg_material_lp_rgb(QLCG_BMAT_PLASTER));
    qlcg_item_box(builder, 0, .13, 0, 1, .13, .20, QLCG_BMAT_STONE, stone);
    qlcg_item_box(builder, 0, 1.59, 0, 1, .085, .26, QLCG_BMAT_TILE, qlcg_material_lp_rgb(QLCG_BMAT_TILE));
    for (int i = -1; i <= 1; i += 2)
        qlcg_item_box(builder, i*.91, .87, 0, .082, .87, .21, QLCG_BMAT_STONE, stone);
}