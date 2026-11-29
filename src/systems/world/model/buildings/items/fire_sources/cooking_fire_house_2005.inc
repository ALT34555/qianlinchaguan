/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_2005_collision_scalars[]={
    1.25,0.75,0.25,0,-0.25,-1.25,-0.5,0.5,1,4,-0.75,4.25,
};
static const uint8_t item_cooking_fire_house_2005_collision_boxes[][7]={
    {0,1,2,2,3,1,0},{0,2,2,2,3,1,0},{0,4,2,2,3,1,0},{5,2,2,1,3,1,0},{6,3,7,7,3,8,0},
    {7,3,7,7,3,9,0},{3,1,8,2,3,1,0},{1,10,2,2,3,9,0},{2,10,2,2,3,9,0},{1,4,1,1,9,11,0},
};
static const uint8_t item_cooking_fire_house_2005_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_2005_collision={item_cooking_fire_house_2005_collision_scalars,item_cooking_fire_house_2005_collision_boxes,item_cooking_fire_house_2005_collision_indices,0};
static const QlcgBuildingSocket item_extension_2660_s[]={{"socket_fire_left",{-0.46,0.225,0.2725},{0,0,0,1},NULL,0},{"socket_fire_right",{0.46,0.225,0.2725},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2660_d[]={{0,936,0}};
#define ITEM_ROW_item_fire_sources_stove_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+137,QLCG_ITEM_FIRE,{"item_fire_sources_stove_6","炉灶",&item_meshes[137],{2.04,4.15,1.16},{-1.02,0,-0.5825},{1.02,4.155,0.5825},item_extension_2660_s,2,item_extension_2660_d,1,"house_2005","house_2005_room_1_kitchen_connected_brick_stove",QLCG_BUILDING_ITEM,&item_cooking_fire_house_2005_collision,10,0,qlcg_building_material_pool+253000,5,1},1444624,336,936,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
