/* 自动生成的公共建筑物品 */
static const float item_doors_house_1004_collision_scalars[]={
    0.25,-0.25,0.75,0,2,-0.75,1,1.75,1.85,
};
static const uint8_t item_doors_house_1004_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,1,0,0,3,4,0},{3,1,6,0,7,4,0},{0,0,2,0,0,7,0},{5,0,0,0,0,7,0},
    {3,0,6,0,7,8,0},{5,0,0,0,7,8,0},{2,0,0,0,7,8,0},{0,0,0,0,7,8,0},
};
static const uint8_t item_doors_house_1004_collision_indices[]={
    0,1,2,3,4,5,0,1,2,6,7,8,
};
static const QlcgBuildingColliderPool item_doors_house_1004_collision={item_doors_house_1004_collision_scalars,item_doors_house_1004_collision_boxes,item_doors_house_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_1135_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1135_d[]={{0,624,0}};
static const QlcgBuildingDraw item_extension_1136_d[]={{0,1092,0}};
static const QlcgBuildingSocket item_extension_1137_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_0d2fd2a07ab68aa1",{-0.7,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_c8189ba9531df427",{0.5,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_1137_d[]={{0,696,0}};
#define ITEM_ROW_item_doors_door_32 {QLCG_BUILDING_ITEM_GENERATED_BASE+55,QLCG_ITEM_DOOR,{"item_doors_door_32","木板门",&item_meshes[55],{1.9,1.96,0.15},{-0.95,0,-0.0775},{0.95,1.96,0.0775},item_extension_1135_s,1,item_extension_1135_d,1,"house_1004","house_1004_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_1004_collision,6,0,qlcg_building_material_pool+248387,4,1},496588,312,624,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_33 {QLCG_BUILDING_ITEM_GENERATED_BASE+56,QLCG_ITEM_DOOR,{"item_doors_door_33","悬挂盾牌的木板门",&item_meshes[56],{1.9,1.96,0.18},{-0.95,0,-0.0875},{0.95,1.96,0.0875},item_extension_1135_s,1,item_extension_1136_d,1,"house_1004","house_1004_door_1_shield",QLCG_BUILDING_ITEM,&item_doors_house_1004_collision,6,0,qlcg_building_material_pool+252460,8,1},501580,493,1092,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_34 {QLCG_BUILDING_ITEM_GENERATED_BASE+57,QLCG_ITEM_DOOR,{"item_doors_door_34","悬挂植物装饰的门",&item_meshes[57],{1.9,1.96,0.41},{-0.95,0,-0.205},{0.95,1.96,0.205},item_extension_1137_s,3,item_extension_1137_d,1,"house_1004","house_1004_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_1004_collision,6,0,qlcg_building_material_pool+248387,5,7},509680,360,696,2.2,2.2,0}
