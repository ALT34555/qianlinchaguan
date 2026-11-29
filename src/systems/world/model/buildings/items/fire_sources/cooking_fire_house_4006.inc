/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_4006_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_cooking_fire_house_4006_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{1,3,1,1,0,2,0},{3,3,1,1,0,2,0},
};
static const uint8_t item_cooking_fire_house_4006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_4006_collision={item_cooking_fire_house_4006_collision_scalars,item_cooking_fire_house_4006_collision_boxes,item_cooking_fire_house_4006_collision_indices,0};
static const QlcgBuildingSocket item_extension_8102_s[]={{"socket_fire",{0,0.53,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_8102_d[]={{0,300,0}};
#define ITEM_ROW_item_fire_sources_stove_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+266,QLCG_ITEM_FIRE,{"item_fire_sources_stove_11","炉灶",&item_meshes[266],{0.82,0.57,0.86},{-0.408954,0,-0.43},{0.408954,0.57,0.43},item_extension_8102_s,1,item_extension_8102_d,1,"house_4006","house_4006_room_1_tea_finish_small_warming_stove",QLCG_BUILDING_ITEM,&item_cooking_fire_house_4006_collision,3,0,qlcg_building_material_pool+60274,1,1},3279760,60,300,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
