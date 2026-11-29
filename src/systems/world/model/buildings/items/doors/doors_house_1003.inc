/* 自动生成的公共建筑物品 */
static const float item_doors_house_1003_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,1.5,2.25,-0.75,1.75,0.75,
};
static const uint8_t item_doors_house_1003_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,3,8,0},{9,0,0,0,2,3,0},
    {5,2,0,6,3,8,0},{9,2,0,6,10,8,0},{1,0,0,0,2,3,0},{11,0,0,0,2,3,0},{11,2,0,6,10,8,0},
    {1,2,0,6,3,8,0},{2,2,6,6,3,8,0},{2,0,6,0,2,10,0},
};
static const uint8_t item_doors_house_1003_collision_indices[]={
    0,1,2,3,4,1,2,5,6,7,8,9,10,11,12,
};
static const QlcgBuildingColliderPool item_doors_house_1003_collision={item_doors_house_1003_collision_scalars,item_doors_house_1003_collision_boxes,item_doors_house_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_963_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_963_d[]={{0,624,0}};
static const QlcgBuildingDraw item_extension_964_d[]={{0,960,0}};
static const QlcgBuildingDraw item_extension_965_d[]={{0,624,0},{624,36,2},{660,96,0},{756,96,2}};
#define ITEM_ROW_item_doors_door_28 {QLCG_BUILDING_ITEM_GENERATED_BASE+51,QLCG_ITEM_DOOR,{"item_doors_door_28","木板门",&item_meshes[51],{2.2,2.2,0.24},{-1.1,0,-0.12},{1.1,2.2,0.12},item_extension_963_s,1,item_extension_963_d,1,"house_1003","house_1003_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_1003_collision,4,0,qlcg_building_material_pool+252682,4,1},473584,340,624,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_29 {QLCG_BUILDING_ITEM_GENERATED_BASE+52,QLCG_ITEM_DOOR,{"item_doors_door_29","骨头装饰木板门",&item_meshes[52],{2.2,2.2,0.34},{-1.1,0,-0.17},{1.1,2.2,0.17},item_extension_963_s,1,item_extension_964_d,1,"house_1003","house_1003_door_1_bone",QLCG_BUILDING_ITEM,&item_doors_house_1003_collision,11,0,qlcg_building_material_pool+253005,5,5},478912,521,960,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_30 {QLCG_BUILDING_ITEM_GENERATED_BASE+53,QLCG_ITEM_DOOR,{"item_doors_door_30","叶片装饰木板门",&item_meshes[53],{2.2,2.2,0.26},{-1.1,0,-0.130526},{1.1,2.2,0.130526},item_extension_963_s,1,item_extension_965_d,4,"house_1003","house_1003_door_1_leaf",QLCG_BUILDING_ITEM,&item_doors_house_1003_collision,4,0,qlcg_building_material_pool+252682,7,1},487084,494,852,2.2,2.2,0}
