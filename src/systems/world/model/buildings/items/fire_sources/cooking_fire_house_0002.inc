/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_0002_collision_scalars[]={
    1.5,0.25,0.5,0,2,0.75,1.75,1.25,1,-0.25,-0.75,-1.25,
    -1.75,1.85,-2.25,
};
static const uint8_t item_cooking_fire_house_0002_collision_boxes[][7]={
    {0,1,2,1,3,4,0},{5,1,1,1,3,6,0},{7,7,1,1,3,2,0},{7,5,1,1,1,2,0},{5,8,1,2,3,2,0},
    {1,0,1,2,3,2,0},{9,0,1,2,3,2,0},{10,7,1,1,3,2,0},{10,5,1,1,3,2,0},{11,5,1,1,1,2,0},
    {11,7,1,1,3,2,0},{11,1,1,1,3,4,0},{10,1,1,1,3,6,0},{11,10,1,1,1,2,0},{11,9,1,1,3,0,0},
    {10,9,1,1,3,2,0},{3,10,8,1,3,2,0},{3,11,2,1,3,5,0},{5,9,1,1,3,2,0},{7,9,1,1,3,0,0},
    {7,10,1,1,1,2,0},{3,5,2,1,1,6,0},{3,1,2,1,1,6,0},{1,9,1,1,1,6,0},{9,9,1,1,1,0,0},
    {12,1,1,1,3,4,0},{11,1,1,1,6,4,0},{12,1,1,1,6,4,0},{0,1,2,1,6,4,0},{3,1,8,1,6,13,0},
    {1,9,1,1,6,13,0},{3,5,2,1,6,13,0},{12,6,1,1,3,5,0},{12,7,1,1,3,5,0},{14,6,1,1,3,5,0},
    {4,6,2,1,3,5,0},{4,7,2,1,3,5,0},{1,12,1,1,3,5,0},{9,12,1,1,3,5,0},
};
static const uint8_t item_cooking_fire_house_0002_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_0002_collision={item_cooking_fire_house_0002_collision_scalars,item_cooking_fire_house_0002_collision_boxes,item_cooking_fire_house_0002_collision_indices,0};
static const QlcgBuildingSocket item_extension_370_s[]={{"socket_fire",{0.001753,0.7019,0.276113},{0,0,0,1},NULL,0},{"socket_campfire",{0.001753,0.2519,0.276113},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_370_d[]={{0,1704,0}};
#define ITEM_ROW_item_fire_sources_campfire_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+11,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_2","篝火",&item_meshes[11],{4.15,1.9,3.85},{-2.077447,0,-1.92453},{2.077447,1.901902,1.92453},item_extension_370_s,2,item_extension_370_d,1,"house_0002","house_0002_yard_1_campfire",QLCG_BUILDING_ITEM,&item_cooking_fire_house_0002_collision,39,0,qlcg_building_material_pool+252917,6,1},174856,628,1704,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
