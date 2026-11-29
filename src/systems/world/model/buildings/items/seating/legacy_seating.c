#include "../legacy_items.h"
#include "systems/dolls/doll_life.h"

const QlcgBuildingSocket qlcg_item_wood_seat[] = {
    {.name="socket_seat_chair_01", .position={0, QLCG_DOLL_CHAIR_HEIGHT+.025, 0}, .quaternion={0, 0, 0, 1}}
};
const QlcgBuildingSocket qlcg_item_stump_seat[] = {
    {.name="socket_seat_chair_01", .position={0, .45, 0}, .quaternion={0, 0, 0, 1}}
};

void qlcg_item_legacy_seating(QlcgItemBuilder *builder, int id) {
    const LpRgb wood = qlcg_material_lp_rgb(QLCG_BMAT_WOOD), bamboo = qlcg_material_lp_rgb(QLCG_BMAT_BAMBOO),
                stone = qlcg_material_lp_rgb(QLCG_BMAT_STONE);
    switch (id) {
        case HAND_STUMP:
        case HAND_STONE_STOOL:
            qlcg_item_prism(builder, (double[]){0, 0, 0}, .28, .28, 0, .45, 10,
                            id == HAND_STUMP ? QLCG_BMAT_WOOD : QLCG_BMAT_STONE,
                            id == HAND_STUMP ? wood : stone);
            return;
        case HAND_WOOD_CHAIR:
            for (int i = -1; i <= 1; i += 2)
                for (int j = -1; j <= 1; j += 2)
                    qlcg_item_box(builder, i*.19, .20, j*.18, .025, .20, .025, QLCG_BMAT_WOOD, wood);
            qlcg_item_box(builder, 0, QLCG_DOLL_CHAIR_HEIGHT, 0, .23, .025, .22, QLCG_BMAT_BAMBOO, bamboo);
            qlcg_item_box(builder, 0, .62, -.18, .21, .20, .025, QLCG_BMAT_WOOD, wood);
            return;
    }
}