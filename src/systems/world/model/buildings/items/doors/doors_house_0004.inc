/* 自动生成的公共建筑物品 */
static const float item_doors_house_0004_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,2.1,-0.5,1,1.75,-0.75,
    1.5,1.6,1.85,
};
static const uint8_t item_doors_house_0004_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{0,0,1,0,3,7,0},{0,4,1,0,3,7,0},
    {5,0,0,0,3,7,0},{5,4,0,0,3,7,0},{8,0,6,0,2,3,0},{2,0,9,0,10,3,0},{8,4,6,0,3,7,0},
    {9,0,6,0,2,3,0},{9,4,6,0,3,7,0},{1,0,0,0,3,7,0},{0,4,0,0,10,3,0},{0,0,0,0,0,10,0},
    {5,4,0,0,2,3,0},{2,4,9,0,10,3,0},{1,4,0,0,3,7,0},{11,0,0,0,12,13,0},{0,0,0,0,12,13,0},
    {2,0,9,0,10,14,0},
};
static const uint8_t item_doors_house_0004_collision_indices[]={
    0,1,2,3,4,5,6,7,1,2,8,9,10,11,5,12,6,13,14,1,15,16,6,17,
    18,19,20,
};
static const QlcgBuildingColliderPool item_doors_house_0004_collision={item_doors_house_0004_collision_scalars,item_doors_house_0004_collision_boxes,item_doors_house_0004_collision_indices,0};
static const QlcgBuildingSocket item_extension_407_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_407_d[]={{0,576,0}};
static const QlcgBuildingDraw item_extension_408_d[]={{0,2958,0}};
static const QlcgBuildingSocket item_extension_409_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_304b9ca0d6d41d1b",{-0.636764,1.57,0.259798},{0,0.029996,0,0.99955},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_03f6fe01b969b0ed",{0.337304,1.57,0.191809},{0,-0.029996,0,0.99955},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_409_d[]={{0,960,0}};
#define ITEM_ROW_item_doors_door_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+21,QLCG_ITEM_DOOR,{"item_doors_door_13","粗木板门",&item_meshes[21],{2.02,2.1,0.23},{-1.01,0,-0.112669},{1.01,2.099282,0.112669},item_extension_407_s,1,item_extension_407_d,1,"house_0004","house_0004_door_1_woodplank",QLCG_BUILDING_ITEM,&item_doors_house_0004_collision,7,0,qlcg_building_material_pool+252675,7,1},268876,318,576,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_14 {QLCG_BUILDING_ITEM_GENERATED_BASE+22,QLCG_ITEM_DOOR,{"item_doors_door_14","渔网装饰木板门",&item_meshes[22],{2.02,2.1,0.3},{-1.01,0,-0.148676},{1.01,2.099282,0.148676},item_extension_407_s,1,item_extension_408_d,1,"house_0004","house_0004_door_1_net",QLCG_BUILDING_ITEM,&item_doors_house_0004_collision,12,0,qlcg_building_material_pool+250176,15,8},273844,1206,2958,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_15 {QLCG_BUILDING_ITEM_GENERATED_BASE+23,QLCG_ITEM_DOOR,{"item_doors_door_15","叶片装饰木板门",&item_meshes[23],{2.02,2.1,0.54},{-1.01,0,-0.272179},{1.01,2.099282,0.272179},item_extension_409_s,3,item_extension_409_d,1,"house_0004","house_0004_door_1_leaf",QLCG_BUILDING_ITEM,&item_doors_house_0004_collision,8,0,qlcg_building_material_pool+250975,13,20},294232,556,960,2.2,2.2,0}
