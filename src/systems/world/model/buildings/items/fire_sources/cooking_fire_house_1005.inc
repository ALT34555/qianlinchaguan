/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_1005_collision_scalars[]={
    0.75,0.25,0,-0.25,-0.75,0.5,1,
};
static const uint8_t item_cooking_fire_house_1005_collision_boxes[][7]={
    {0,1,1,1,2,0,0},{0,3,1,1,2,0,0},{4,2,1,5,2,0,0},{2,2,5,5,2,6,0},
};
static const uint8_t item_cooking_fire_house_1005_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_1005_collision={item_cooking_fire_house_1005_collision_scalars,item_cooking_fire_house_1005_collision_boxes,item_cooking_fire_house_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_1169_s[]={{"socket_fire",{0,0.2,0.13},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1169_d[]={{0,456,0}};
#define ITEM_ROW_item_fire_sources_stove_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+60,QLCG_ITEM_FIRE,{"item_fire_sources_stove_4","炉灶",&item_meshes[60],{1.1,0.9,0.86},{-0.55,0,-0.43},{0.55,0.9,0.43},item_extension_1169_s,1,item_extension_1169_d,1,"house_1005","house_1005_room_1_kitchen_brick_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_house_1005_collision,4,0,qlcg_building_material_pool+253070,4,1},525496,186,456,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
