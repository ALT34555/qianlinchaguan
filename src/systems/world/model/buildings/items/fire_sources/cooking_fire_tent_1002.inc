/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_tent_1002_collision_scalars[]={
    0.25,0,1,0.75,-0.25,-0.75,0.5,
};
static const uint8_t item_cooking_fire_tent_1002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{3,0,0,0,1,0,0},{3,4,0,0,1,0,0},{0,4,0,0,1,2,0},{0,3,0,0,1,0,0},
    {4,0,0,0,1,2,0},{4,3,0,0,1,0,0},{5,0,0,0,1,0,0},{4,4,0,0,1,2,0},{5,4,0,0,1,0,0},
    {1,5,6,0,1,0,0},
};
static const uint8_t item_cooking_fire_tent_1002_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,
};
static const QlcgBuildingColliderPool item_cooking_fire_tent_1002_collision={item_cooking_fire_tent_1002_collision_scalars,item_cooking_fire_tent_1002_collision_boxes,item_cooking_fire_tent_1002_collision_indices,0};
static const QlcgBuildingSocket item_extension_14217_s[]={{"socket_fire",{-0.00824,0.303484,0},{0,0,0,1},NULL,0},{"socket_light_house_1",{-0.00824,0.411484,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14217_d[]={{0,1980,2}};
#define ITEM_ROW_item_fire_sources_stove_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+340,QLCG_ITEM_FIRE,{"item_fire_sources_stove_13","炉灶",&item_meshes[340],{1.32,0.89,1.27},{-0.658587,0,-0.633293},{0.658587,0.89457,0.633293},item_extension_14217_s,2,item_extension_14217_d,1,"tent_1002","tent_1002_yard_1_field_kitchen_Charcoal_cooking_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_1002_collision,11,0,qlcg_building_material_pool+249992,5,1},4368340,894,1980,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
