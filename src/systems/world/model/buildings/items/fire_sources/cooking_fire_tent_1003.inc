/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_tent_1003_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_cooking_fire_tent_1003_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{1,3,1,1,0,2,0},{3,3,1,1,0,2,0},{0,3,2,1,0,2,0},
};
static const uint8_t item_cooking_fire_tent_1003_collision_indices[]={
    0,1,2,0,3,
};
static const QlcgBuildingColliderPool item_cooking_fire_tent_1003_collision={item_cooking_fire_tent_1003_collision_scalars,item_cooking_fire_tent_1003_collision_boxes,item_cooking_fire_tent_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_14248_s[]={{"socket_fire",{0,0.368416,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14248_d[]={{0,720,2}};
static const QlcgBuildingSocket item_extension_14293_s[]={{"socket_fire",{0,0.35,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14293_d[]={{0,396,2}};
#define ITEM_ROW_item_fire_sources_brazier_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+343,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_7","火盆",&item_meshes[343],{0.74,0.48,0.74},{-0.37,0,-0.37},{0.37,0.483116,0.37},item_extension_14248_s,1,item_extension_14248_d,1,"tent_1003","tent_1003_room_1_baking_Field_brazier",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_1003_collision,3,0,qlcg_building_material_pool+179305,1,1},4389196,175,720,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
#define ITEM_ROW_item_fire_sources_brazier_19 {QLCG_BUILDING_ITEM_GENERATED_BASE+474,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_19","火盆",&item_meshes[474],{0.93,0.47,0.98},{-0.466018,0,-0.49},{0.466018,0.47,0.49},item_extension_14293_s,1,item_extension_14293_d,1,"tent_1003","tent_1003_yard_1_grain_mortar",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_1003_collision,2,0,qlcg_building_material_pool+249452,3,4},4852090,125,396,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
