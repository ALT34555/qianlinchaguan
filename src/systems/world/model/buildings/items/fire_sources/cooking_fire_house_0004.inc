/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_0004_collision_scalars[]={
    1.25,0.25,0,1,1.75,0.5,-0.25,0.75,-0.75,-1.25,-1.75,-1,
    -0.5,-2.25,2.25,
};
static const uint8_t item_cooking_fire_house_0004_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{4,1,1,1,2,5,0},{4,6,1,1,2,5,0},{0,6,1,1,2,5,0},{0,0,1,1,2,5,0},
    {0,7,1,1,2,7,0},{7,0,1,7,2,5,0},{1,0,1,1,2,5,0},{6,0,1,1,2,0,0},{8,0,1,1,2,5,0},
    {6,4,1,1,2,5,0},{8,7,1,1,2,5,0},{9,3,1,5,2,5,0},{9,2,1,5,2,5,0},{10,6,1,1,2,5,0},
    {10,5,1,5,2,7,0},{11,8,5,1,2,5,0},{12,9,5,1,2,5,0},{6,10,1,1,2,5,0},{1,11,1,5,2,0,0},
    {3,11,5,5,2,5,0},{7,10,1,1,2,5,0},{1,7,1,1,2,5,0},{7,1,1,1,2,0,0},{7,6,1,1,2,1,0},
    {6,8,1,1,2,1,0},{8,6,1,1,2,0,0},{8,1,1,1,2,1,0},{6,7,1,1,2,0,0},{1,1,1,1,2,3,0},
    {1,6,1,1,2,3,0},{6,2,1,5,2,3,0},{4,7,1,1,2,1,0},{1,10,1,1,2,1,0},{13,7,1,1,2,7,0},
    {13,1,1,1,2,7,0},{14,8,1,1,2,7,0},{14,9,1,1,2,7,0},{4,8,1,1,2,7,0},
};
static const uint8_t item_cooking_fire_house_0004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_0004_collision={item_cooking_fire_house_0004_collision_scalars,item_cooking_fire_house_0004_collision_boxes,item_cooking_fire_house_0004_collision_indices,0};
static const QlcgBuildingSocket item_extension_405_s[]={{"socket_fire",{0.061023,0.691885,0.006099},{0,0,0,1},NULL,0},{"socket_campfire",{0.061023,0.241885,0.006099},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_405_d[]={{0,1800,0}};
#define ITEM_ROW_item_fire_sources_campfire_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+19,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_4","篝火",&item_meshes[19],{4.88,1.23,3.66},{-2.438887,0,-1.83148},{2.438887,1.228974,1.83148},item_extension_405_s,2,item_extension_405_d,1,"house_0004","house_0004_yard_1_campfire",QLCG_BUILDING_ITEM,&item_cooking_fire_house_0004_collision,39,0,qlcg_building_material_pool+251774,11,1},247012,740,1800,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
