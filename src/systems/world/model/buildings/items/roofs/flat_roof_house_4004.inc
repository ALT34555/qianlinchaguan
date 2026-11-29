/* 自动生成的公共建筑物品 */
static const float item_flat_roof_house_4004_collision_scalars[]={
    3.75,0.25,0,0.75,-3.75,-0.25,-3.5,0.5,3.5,-3.25,2.75,2.25,
    1.75,1.25,-0.75,-1.25,-1.75,-2.25,-2.75,3,3.25,-0.5,2,1,
    1.5,2.5,
};
static const uint8_t item_flat_roof_house_4004_collision_boxes[][7]={
    {0,1,1,0,2,3,0},{0,4,1,1,2,3,0},{5,6,0,7,2,3,0},{5,8,0,7,2,3,0},{9,10,1,1,2,3,0},
    {9,11,1,1,2,3,0},{9,12,1,1,2,3,0},{9,13,1,1,2,3,0},{9,3,1,1,2,3,0},{9,1,1,1,2,3,0},
    {9,5,1,1,2,3,0},{9,14,1,1,2,3,0},{9,15,1,1,2,3,0},{9,16,1,1,2,3,0},{9,17,1,1,2,3,0},
    {9,18,1,1,2,3,0},{4,2,1,19,2,3,0},{20,2,1,19,2,3,0},{2,2,19,19,2,1,0},{8,15,7,11,11,19,0},
    {20,4,1,1,11,19,0},{21,6,8,7,11,19,0},{20,0,1,1,11,19,0},{8,20,7,1,11,19,0},{21,8,8,7,11,19,0},
    {9,10,1,1,11,19,0},{9,11,1,1,11,19,0},{9,12,1,1,11,19,0},{9,13,1,1,11,19,0},{9,3,1,1,11,19,0},
    {9,1,1,1,11,19,0},{9,5,1,1,11,19,0},{9,14,1,1,11,19,0},{9,15,1,1,11,19,0},{9,16,1,1,11,19,0},
    {9,17,1,1,11,19,0},{9,18,1,1,11,19,0},{4,2,1,19,11,19,0},{20,22,1,23,11,19,0},{0,24,1,7,2,10,0},
    {20,24,1,7,2,10,0},{0,24,1,7,12,19,0},{0,10,1,1,11,19,0},{0,11,1,1,11,19,0},{2,2,19,19,11,25,0},
};
static const uint8_t item_flat_roof_house_4004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,
};
static const QlcgBuildingColliderPool item_flat_roof_house_4004_collision={item_flat_roof_house_4004_collision_scalars,item_flat_roof_house_4004_collision_boxes,item_flat_roof_house_4004_collision_indices,0};
static const QlcgBuildingSocket item_extension_6807_s[]={{"socket_surface_min",{-3.579126,0.16,-3.579126},{0,0,0,1},NULL,0},{"socket_surface_max",{3.579126,0.16,3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-3.579126,0,-3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_max",{3.579126,0,3.579126},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6807_d[]={{0,612,0}};
static const QlcgBuildingSocket item_extension_7113_s[]={{"socket_surface_min",{-3.686499,2.424061,-3.579126},{0,0,0,1},NULL,0},{"socket_surface_max",{3.471753,2.424061,3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-3.686499,2.264061,-3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_max",{3.471753,2.264061,3.579126},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_7113_d[]={{0,1152,0}};
#define ITEM_ROW_item_roofs_flat_roof_26 {QLCG_BUILDING_ITEM_GENERATED_BASE+979,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_26","平顶",&item_meshes[976],{7.47,0.75,7.47},{-3.7375,0,-3.7375},{3.7375,0.7525,3.7375},item_extension_6807_s,4,item_extension_6807_d,1,"house_4004","house_4004_room_1_living_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_4004_collision,19,0,qlcg_building_material_pool+249367,17,1},6788938,392,612,7.47,0,7.47}
#define ITEM_ROW_item_roofs_flat_roof_27 {QLCG_BUILDING_ITEM_GENERATED_BASE+984,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_27","平顶",&item_meshes[981],{7.69,3.02,7.47},{-3.844873,0,-3.7375},{3.844873,3.016561,3.7375},item_extension_7113_s,4,item_extension_7113_d,1,"house_4004","house_4004_room_3_harbor_tower_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_4004_collision,26,0,qlcg_building_material_pool+247910,21,20},6807826,752,1152,7.69,0,7.47}
