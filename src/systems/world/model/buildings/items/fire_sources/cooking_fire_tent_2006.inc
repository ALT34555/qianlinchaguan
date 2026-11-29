/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_tent_2006_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_cooking_fire_tent_2006_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_cooking_fire_tent_2006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_cooking_fire_tent_2006_collision={item_cooking_fire_tent_2006_collision_scalars,item_cooking_fire_tent_2006_collision_boxes,item_cooking_fire_tent_2006_collision_indices,0};
static const QlcgBuildingSocket item_extension_14528_s[]={{"socket_fire",{0,0.2232,0},{0,0,0,1},NULL,0},{"socket_light_house_1",{0,0.3096,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14528_d[]={{0,432,2}};
#define ITEM_ROW_item_fire_sources_stove_15 {QLCG_BUILDING_ITEM_GENERATED_BASE+357,QLCG_ITEM_FIRE,{"item_fire_sources_stove_15","灰陶风炉",&item_meshes[357],{0.37,0.28,0.37},{-0.18504,0,-0.18504},{0.18504,0.2808,0.18504},item_extension_14528_s,2,item_extension_14528_d,1,"tent_2006","tent_2006_room_2_council",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_2006_collision,3,0,qlcg_building_material_pool+136223,1,1},4475188,74,432,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
