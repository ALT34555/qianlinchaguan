/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_tent_1005_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,-0.5,1,
};
static const uint8_t item_cooking_fire_tent_1005_collision_boxes[][7]={
    {0,1,1,0,2,0,0},{3,0,3,0,2,0,0},{4,0,0,0,2,0,0},{1,4,0,0,2,0,0},{0,4,0,0,2,0,0},
    {1,5,0,0,2,0,0},{0,5,0,0,2,0,0},{4,6,0,3,2,0,0},{5,2,0,7,2,0,0},
};
static const uint8_t item_cooking_fire_tent_1005_collision_indices[]={
    0,1,2,3,4,5,6,7,8,
};
static const QlcgBuildingColliderPool item_cooking_fire_tent_1005_collision={item_cooking_fire_tent_1005_collision_scalars,item_cooking_fire_tent_1005_collision_boxes,item_cooking_fire_tent_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_14365_s[]={{"socket_light_house_1",{0,0.571624,-0.021517},{0,0,0,1},NULL,0},{"socket_fire",{0,0.221624,-0.021517},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14365_d[]={{0,540,2}};
#define ITEM_ROW_item_fire_sources_stove_17 {QLCG_BUILDING_ITEM_GENERATED_BASE+478,QLCG_ITEM_FIRE,{"item_fire_sources_stove_17","炉灶",&item_meshes[478],{1.54,0.32,1.52},{-0.770996,0,-0.761373},{0.770996,0.323247,0.761373},item_extension_14365_s,2,item_extension_14365_d,1,"tent_1005","tent_1005_yard_1_field_kitchen",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_1005_collision,9,0,qlcg_building_material_pool+118791,1,1},4866754,540,540,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
