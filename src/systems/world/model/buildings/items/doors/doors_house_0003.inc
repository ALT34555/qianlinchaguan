/* 自动生成的公共建筑物品 */
static const float item_doors_house_0003_collision_scalars[]={
    -0.75,0.25,0,2.5,-0.25,-1.25,0.5,1,1.75,2.25,1.25,0.75,
    -0.5,1.5,
};
static const uint8_t item_doors_house_0003_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,6,2,3,0},{2,1,7,1,8,3,0},{2,4,7,1,8,3,0},
    {5,2,1,6,9,3,0},{10,1,1,1,2,3,0},{10,4,1,1,2,3,0},{11,2,1,6,2,3,0},{10,1,1,1,9,3,0},
    {10,4,1,1,9,3,0},{2,1,6,1,1,9,0},{2,4,6,1,1,9,0},{5,4,1,1,2,3,0},{12,1,6,1,8,3,0},
    {11,4,1,1,2,3,0},{1,1,1,1,9,3,0},{11,1,1,1,8,3,0},{4,1,1,1,1,9,0},{1,1,1,1,10,13,0},
    {11,1,1,1,6,8,0},
};
static const uint8_t item_doors_house_0003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,0,1,13,14,4,5,6,7,15,9,10,
    16,17,12,18,19,20,
};
static const QlcgBuildingColliderPool item_doors_house_0003_collision={item_doors_house_0003_collision_scalars,item_doors_house_0003_collision_boxes,item_doors_house_0003_collision_indices,0};
static const QlcgBuildingSocket item_extension_395_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_395_d[]={{0,504,0}};
static const QlcgBuildingDraw item_extension_396_d[]={{0,720,0}};
static const QlcgBuildingDraw item_extension_397_d[]={{0,1596,0}};
#define ITEM_ROW_item_doors_door_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+16,QLCG_ITEM_DOOR,{"item_doors_door_10","木板门",&item_meshes[16],{2.3,2.49,0.26},{-1.15,0,-0.13},{1.15,2.490263,0.13},item_extension_395_s,1,item_extension_395_d,1,"house_0003","house_0003_door_1_woodplank",QLCG_BUILDING_ITEM,&item_doors_house_0003_collision,13,0,qlcg_building_material_pool+253090,4,1},221704,270,504,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+17,QLCG_ITEM_DOOR,{"item_doors_door_11","织物装饰的木板门",&item_meshes[17],{2.3,2.49,0.26},{-1.15,0,-0.1325},{1.15,2.490263,0.1325},item_extension_395_s,1,item_extension_396_d,1,"house_0003","house_0003_door_1_woodplank_fabric",QLCG_BUILDING_ITEM,&item_doors_house_0003_collision,13,0,qlcg_building_material_pool+252887,6,1},225952,414,720,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_12 {QLCG_BUILDING_ITEM_GENERATED_BASE+18,QLCG_ITEM_DOOR,{"item_doors_door_12","叶片装饰的木板门",&item_meshes[18],{2.3,2.49,0.41},{-1.15,0,-0.203536},{1.15,2.490263,0.203536},item_extension_395_s,1,item_extension_397_d,1,"house_0003","house_0003_door_1_woodplank_leaves",QLCG_BUILDING_ITEM,&item_doors_house_0003_collision,17,0,qlcg_building_material_pool+245540,27,14},232360,955,1596,2.2,2.2,0}
