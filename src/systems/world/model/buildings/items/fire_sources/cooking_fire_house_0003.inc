/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_0003_collision_scalars[]={
    0.75,-0.25,0.25,0,1.25,0.5,-0.75,-0.5,-1,-1.25,0.35,-1.75,
    1.75,2.25,1.5,2,-1.5,-2.25,
};
static const uint8_t item_cooking_fire_house_0003_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{4,2,2,0,3,5,0},{4,6,2,2,3,5,0},{0,5,2,5,3,5,0},{2,0,2,2,3,5,0},
    {2,2,2,2,2,5,0},{1,0,2,2,3,5,0},{7,2,5,2,3,5,0},{8,1,5,2,3,5,0},{9,6,2,2,2,10,0},
    {6,6,2,2,3,5,0},{6,9,2,2,3,2,0},{2,9,0,2,3,5,0},{1,11,2,2,3,2,0},{2,6,2,2,3,12,0},
    {0,6,2,2,3,5,0},{4,9,2,2,2,5,0},{3,1,5,2,2,13,0},{1,6,2,2,2,14,0},{2,1,2,2,15,13,0},
    {1,1,2,2,15,13,0},{16,4,5,2,3,0,0},{11,0,2,2,3,0,0},{17,4,2,2,3,0,0},{15,4,5,2,3,0,0},
    {12,12,2,2,3,0,0},{12,0,2,2,3,0,0},{4,4,2,2,3,0,0},
};
static const uint8_t item_cooking_fire_house_0003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_0003_collision={item_cooking_fire_house_0003_collision_scalars,item_cooking_fire_house_0003_collision_boxes,item_cooking_fire_house_0003_collision_indices,0};
static const QlcgBuildingSocket item_extension_379_s[]={{"socket_fire",{0.053194,0.702052,-0.276824},{0,0,0,1},NULL,0},{"socket_campfire",{0.053194,0.252052,-0.276824},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_379_d[]={{0,2004,0}};
#define ITEM_ROW_item_fire_sources_campfire_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+15,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_3","篝火",&item_meshes[15],{4.07,2.26,3.02},{-2.036938,0,-1.5103},{2.036938,2.26354,1.5103},item_extension_379_s,2,item_extension_379_d,1,"house_0003","house_0003_yard_1_campfire",QLCG_BUILDING_ITEM,&item_cooking_fire_house_0003_collision,28,0,qlcg_building_material_pool+252738,7,1},209320,698,2004,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
