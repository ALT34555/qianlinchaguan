#include "systems/model/buildings/items/item_geometry.h"

#define TABLE_SEATS(x,z) \
    {.name="socket_chair_01", .position={-(x),0,0}, .quaternion={0,.70710678,0,.70710678}}, \
    {.name="socket_chair_02", .position={(x),0,0}, .quaternion={0,-.70710678,0,.70710678}}, \
    {.name="socket_chair_03", .position={0,0,-(z)}, .quaternion={0,0,0,1}}, \
    {.name="socket_chair_04", .position={0,0,(z)}, .quaternion={0,1,0,0}}

#define TABLE_SURFACE(x,y,z) \
    {.name="socket_surface_min", .position={-(x),(y),-(z)}, .quaternion={0,0,0,1}}, \
    {.name="socket_surface_max", .position={(x),(y),(z)}, .quaternion={0,0,0,1}}

const QlcgBuildingSocket qlcg_item_stone_table_seats[] = {TABLE_SEATS(.90,.90),TABLE_SURFACE(.368,.62,.368)};
#undef TABLE_SEATS
#undef TABLE_SURFACE

void qlcg_item_pedestal_table(QlcgItemBuilder *builder) {
    const LpRgb stone=qlcg_material_lp_rgb(QLCG_BMAT_STONE);
    qlcg_item_prism(builder, (double[]){0, 0, 0}, .19, .19, 0, .52, 8, QLCG_BMAT_STONE, stone);
    qlcg_item_prism(builder, (double[]){0, 0, 0}, .54, .54, .5, .62, 12, QLCG_BMAT_STONE, stone);
}
