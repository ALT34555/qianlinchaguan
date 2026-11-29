/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_tent_1004_collision_scalars[]={
    1.25,0.25,0,1.5,-0.25,0.75,0.5,-0.75,-0.5,1,-1.25,-1.75,
    1.75,2.25,3,2,0.125,2.75,
};
static const uint8_t item_cooking_fire_tent_1004_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,6,2,3,0},{5,5,1,1,1,6,0},{1,5,1,1,1,6,0},
    {4,5,1,1,1,6,0},{7,5,1,1,1,6,0},{7,1,1,1,2,3,0},{7,4,1,1,2,3,0},{8,7,6,1,1,6,0},
    {1,7,1,1,1,9,0},{1,10,1,1,1,6,0},{5,7,1,1,1,6,0},{1,1,1,1,1,0,0},{1,4,1,1,1,0,0},
    {4,2,1,6,1,0,0},{10,1,1,1,2,3,0},{10,4,1,1,2,3,0},{10,9,1,6,2,5,0},{11,5,1,1,2,5,0},
    {11,1,1,1,2,5,0},{12,9,1,6,2,5,0},{12,1,1,1,2,5,0},{0,5,1,1,2,5,0},{5,1,1,1,1,3,0},
    {5,4,1,1,1,6,0},{5,5,1,1,2,5,0},{1,5,1,1,1,9,0},{2,0,6,1,1,6,0},{7,5,1,1,2,5,0},
    {7,1,1,1,1,3,0},{7,4,1,1,1,6,0},{7,7,1,1,1,6,0},{2,4,6,1,1,13,0},{2,7,6,1,2,3,0},
    {1,1,1,1,1,14,0},{4,1,1,1,1,14,0},{2,1,6,1,15,14,0},{1,10,1,1,2,16,0},{4,10,1,1,2,16,0},
    {4,4,1,1,17,14,0},
};
static const uint8_t item_cooking_fire_tent_1004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,28,5,29,30,31,32,33,34,12,35,36,37,38,39,40,
};
static const QlcgBuildingColliderPool item_cooking_fire_tent_1004_collision={item_cooking_fire_tent_1004_collision_scalars,item_cooking_fire_tent_1004_collision_boxes,item_cooking_fire_tent_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_14311_s[]={{"socket_fire",{0,0.7,-0.016309},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14311_d[]={{0,1272,0}};
static const QlcgBuildingSocket item_extension_14313_s[]={{"socket_fire",{-0.004842,0.716056,0.067328},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14313_d[]={{0,1728,0}};
#define ITEM_ROW_item_fire_sources_campfire_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+350,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_6","篝火",&item_meshes[350],{3.57,1.44,2.05},{-1.782729,0,-1.023691},{1.782729,1.44,1.023691},item_extension_14311_s,1,item_extension_14311_d,1,"tent_1004","tent_1004_yard_1_campfire_tent_1004_yard_1_campfire",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_1004_collision,24,0,qlcg_building_material_pool+251995,5,1},4424476,614,1272,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
#define ITEM_ROW_item_fire_sources_campfire_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+351,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_7","篝火",&item_meshes[351],{1.99,2.92,2.15},{-0.995158,0,-1.07471},{0.995158,2.915681,1.07471},item_extension_14313_s,1,item_extension_14313_d,1,"tent_1004","tent_1004_yard_1_campfire_pot_tent_1004_yard_1_campfire_pot",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_1004_collision,19,0,qlcg_building_material_pool+252286,7,25},4434388,774,1728,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
