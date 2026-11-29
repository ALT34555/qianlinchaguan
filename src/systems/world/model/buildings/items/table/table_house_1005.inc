/* 自动生成的公共建筑物品 */
static const float item_table_house_1005_collision_scalars[]={
    0.25,0,0.75,-0.25,0.5,
};
static const uint8_t item_table_house_1005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_table_house_1005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_table_house_1005_collision={item_table_house_1005_collision_scalars,item_table_house_1005_collision_boxes,item_table_house_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_1240_s[]={{"socket_surface_min",{-0.321606,0.68,-0.338157},{0,0,0,1},NULL,0},{"socket_surface_max",{0.321606,0.68,0.338157},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.806997,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.806997,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.83},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.83},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_1240_d[]={{0,216,0}};
#define ITEM_ROW_item_table_tea_table_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+796,QLCG_ITEM_TABLE,{"item_table_tea_table_3","茶桌",&item_meshes[796],{0.89,0.68,0.94},{-0.446997,0,-0.47},{0.446997,0.68,0.47},item_extension_1240_s,6,item_extension_1240_d,1,"house_1005","house_1005_room_1_tea",QLCG_BUILDING_ITEM,&item_table_house_1005_collision,3,0,qlcg_building_material_pool+41,1,1},6245878,76,216,0,0,0}
