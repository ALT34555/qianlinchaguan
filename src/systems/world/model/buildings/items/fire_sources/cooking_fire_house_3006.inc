/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_3006_collision_scalars[]={
    0.25,0,0.75,-0.25,-0.75,0.5,0.125,
};
static const uint8_t item_cooking_fire_house_3006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{0,4,0,0,1,2,0},{3,3,0,2,1,2,0},{1,2,5,0,1,6,0},
};
static const uint8_t item_cooking_fire_house_3006_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_3006_collision={item_cooking_fire_house_3006_collision_scalars,item_cooking_fire_house_3006_collision_boxes,item_cooking_fire_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_5040_s[]={{"socket_fire",{0,0.4875,-0.225543},{0,0,0,1},NULL,0},{"socket_light_house_1",{0,0.6375,-0.225543},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_5040_d[]={{0,720,0}};
#define ITEM_ROW_item_fire_sources_stove_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+213,QLCG_ITEM_FIRE,{"item_fire_sources_stove_8","煎茶风炉",&item_meshes[213],{0.9,0.73,1.35},{-0.45,0,-0.675543},{0.45,0.725,0.675543},item_extension_5040_s,2,item_extension_5040_d,1,"house_3006","house_3006_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_cooking_fire_house_3006_collision,5,0,qlcg_building_material_pool+136060,2,1},2459836,175,720,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
