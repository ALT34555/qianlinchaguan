/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_1006_collision_scalars[]={
    0.25,0,0.5,-0.25,-0.75,0.75,0.125,
};
static const uint8_t item_cooking_fire_house_1006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{0,4,0,0,1,2,0},{3,3,0,5,1,2,0},{1,5,2,0,1,6,0},
};
static const uint8_t item_cooking_fire_house_1006_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_1006_collision={item_cooking_fire_house_1006_collision_scalars,item_cooking_fire_house_1006_collision_boxes,item_cooking_fire_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1471_s[]={{"socket_fire",{0,0.39,-0.270543},{0,0,0,1},NULL,0},{"socket_light_house_1_2",{0,0.51,-0.270543},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1471_d[]={{0,720,0}};
#define ITEM_ROW_item_fire_sources_stove_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+75,QLCG_ITEM_FIRE,{"item_fire_sources_stove_5","煎茶风炉",&item_meshes[75],{0.72,0.58,1.26},{-0.36,0,-0.630543},{0.36,0.58,0.630543},item_extension_1471_s,2,item_extension_1471_d,1,"house_1006","house_1006_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_cooking_fire_house_1006_collision,5,0,qlcg_building_material_pool+136060,2,1},635260,175,720,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
