/* 自动生成的公共建筑物品 */
static const float item_doors_house_0001_collision_scalars[]={
    -0.75,0.25,0,2.5,-0.25,-1.25,0.5,1,2,-0.5,2.25,1.25,
    0.75,1.5,1.75,
};
static const uint8_t item_doors_house_0001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,6,2,3,0},{2,1,7,1,8,3,0},{9,4,6,1,10,3,0},
    {5,2,1,6,10,3,0},{11,1,1,1,2,3,0},{11,4,1,1,2,3,0},{12,2,1,6,2,3,0},{11,1,1,1,10,3,0},
    {11,4,1,1,10,3,0},{12,4,1,1,8,3,0},{1,4,1,1,8,3,0},{4,1,1,1,1,10,0},{2,4,6,1,1,10,0},
    {1,1,1,1,6,13,0},{2,1,7,1,14,3,0},{0,4,1,1,14,3,0},{12,4,1,1,14,3,0},{4,4,1,1,10,3,0},
    {1,4,1,1,14,3,0},{2,1,6,1,1,10,0},
};
static const uint8_t item_doors_house_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0,1,2,16,17,5,6,7,
    8,9,10,18,19,20,21,14,
};
static const QlcgBuildingColliderPool item_doors_house_0001_collision={item_doors_house_0001_collision_scalars,item_doors_house_0001_collision_boxes,item_doors_house_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_363_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_363_d[]={{0,720,0}};
static const QlcgBuildingDraw item_extension_364_d[]={{0,672,0}};
#define ITEM_ROW_item_doors_door_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+9,QLCG_ITEM_DOOR,{"item_doors_door_5","草门",&item_meshes[9],{2.3,2.47,0.28},{-1.15,0,-0.142054},{1.15,2.47,0.142054},item_extension_363_s,1,item_extension_363_d,1,"house_0001","house_0001_door_1_grass",QLCG_BUILDING_ITEM,&item_doors_house_0001_collision,16,0,qlcg_building_material_pool+252869,6,1},164152,330,720,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+10,QLCG_ITEM_DOOR,{"item_doors_door_6","木板门",&item_meshes[10],{2.3,2.45,0.29},{-1.15,0,-0.145861},{1.15,2.445263,0.145861},item_extension_363_s,1,item_extension_364_d,1,"house_0001","house_0001_door_1_woodplank",QLCG_BUILDING_ITEM,&item_doors_house_0001_collision,16,0,qlcg_building_material_pool+253010,5,17},169552,330,672,2.2,2.2,0}
