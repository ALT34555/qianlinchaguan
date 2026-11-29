/* 自动生成的公共建筑物品 */
static const float item_flat_roof_house_1004_collision_scalars[]={
    3.75,0.25,0,0.75,-3.75,-0.25,-3.5,0.5,3.5,-3.25,2.75,2.25,
    1.75,1.25,-0.75,-1.25,-1.75,-2.25,-2.75,3,3.25,-1,2,-0.5,
};
static const uint8_t item_flat_roof_house_1004_collision_boxes[][7]={
    {0,1,1,0,2,3,0},{0,4,1,1,2,3,0},{5,6,0,7,2,3,0},{5,8,0,7,2,3,0},{9,10,1,1,2,3,0},
    {9,11,1,1,2,3,0},{9,12,1,1,2,3,0},{9,13,1,1,2,3,0},{9,3,1,1,2,3,0},{9,1,1,1,2,3,0},
    {9,5,1,1,2,3,0},{9,14,1,1,2,3,0},{9,15,1,1,2,3,0},{9,16,1,1,2,3,0},{9,17,1,1,2,3,0},
    {9,18,1,1,2,3,0},{4,2,1,19,2,3,0},{20,2,1,19,2,3,0},{2,2,19,19,2,1,0},{4,21,1,22,2,3,0},
    {4,11,1,3,2,3,0},{23,13,8,1,2,1,0},{2,21,19,22,2,1,0},{2,11,19,3,2,1,0},
};
static const uint8_t item_flat_roof_house_1004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,0,1,2,3,8,
    9,10,11,12,13,14,15,19,4,5,6,20,17,21,22,23,
};
static const QlcgBuildingColliderPool item_flat_roof_house_1004_collision={item_flat_roof_house_1004_collision_scalars,item_flat_roof_house_1004_collision_boxes,item_flat_roof_house_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_976_s[]={{"socket_surface_min",{-3.579126,0.16,-3.579126},{0,0,0,1},NULL,0},{"socket_surface_max",{3.579126,0.16,3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-3.579126,0,-3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_max",{3.579126,0,3.579126},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_976_d[]={{0,324,0}};
static const QlcgBuildingDraw item_extension_1062_d[]={{0,396,0}};
#define ITEM_ROW_item_roofs_flat_roof_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+769,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_4","平顶",&item_meshes[769],{7.2,0.64,7.2},{-3.6,0,-3.6},{3.6,0.64,3.6},item_extension_976_s,4,item_extension_976_d,1,"house_1004","house_1004_room_1_living_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_1004_collision,19,0,qlcg_building_material_pool+251817,8,1},6184174,184,324,7.2,0,7.2}
#define ITEM_ROW_item_roofs_flat_roof_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+787,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_5","平顶",&item_meshes[787],{7.2,0.64,7.2},{-3.6,0,-3.6},{3.6,0.64,3.6},item_extension_976_s,4,item_extension_1062_d,1,"house_1004","house_1004_room_1_netloft_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_1004_collision,21,0,qlcg_building_material_pool+251815,10,20},6219886,232,396,7.2,0,7.2}
