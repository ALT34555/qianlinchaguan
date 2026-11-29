/* 自动生成的公共建筑物品 */
static const float item_doors_house_2004_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,1.75,1.85,1.5,
};
static const uint8_t item_doors_house_2004_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,8,3,0},{5,4,0,0,2,3,0},
    {2,4,7,0,8,3,0},{0,0,1,0,0,8,0},{5,0,0,0,0,8,0},{2,0,7,0,8,9,0},{5,0,0,0,8,9,0},
    {1,0,0,0,8,9,0},{0,0,0,0,8,9,0},{0,4,1,0,8,3,0},{5,4,0,0,8,3,0},{4,0,0,0,8,9,0},
    {4,0,0,0,10,8,0},{5,0,0,0,10,8,0},
};
static const uint8_t item_doors_house_2004_collision_indices[]={
    0,1,2,3,1,4,5,6,7,8,1,4,5,9,10,11,12,13,14,15,16,9,1,4,
};
static const QlcgBuildingColliderPool item_doors_house_2004_collision={item_doors_house_2004_collision_scalars,item_doors_house_2004_collision_boxes,item_doors_house_2004_collision_indices,0};
static const QlcgBuildingSocket item_extension_2638_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2638_d[]={{0,3816,0}};
static const QlcgBuildingDraw item_extension_2639_d[]={{0,1860,0}};
static const QlcgBuildingSocket item_extension_2640_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_0d2fd2a07ab68aa1",{-0.7,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_c8189ba9531df427",{0.5,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_2640_d[]={{0,960,0}};
static const QlcgBuildingSocket item_extension_2641_s[]={{"socket_light_house_2",{-0.48,1.60824,0.08171},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2641_d[]={{0,4896,0}};
#define ITEM_ROW_item_doors_door_61 {QLCG_BUILDING_ITEM_GENERATED_BASE+131,QLCG_ITEM_DOOR,{"item_doors_door_61","铜铆橄榄木门",&item_meshes[131],{1.9,1.96,0.12},{-0.95,0,-0.060731},{0.95,1.96,0.060731},item_extension_2638_s,1,item_extension_2638_d,1,"house_2004","house_2004_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_2004_collision,4,0,qlcg_building_material_pool+231463,22,1},1339372,1396,3816,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_62 {QLCG_BUILDING_ITEM_GENERATED_BASE+132,QLCG_ITEM_DOOR,{"item_doors_door_62","海纹青铜盾门",&item_meshes[132],{1.9,1.96,0.18},{-0.95,0,-0.0875},{0.95,1.96,0.0875},item_extension_2638_s,1,item_extension_2639_d,1,"house_2004","house_2004_door_1_shield",QLCG_BUILDING_ITEM,&item_doors_house_2004_collision,6,0,qlcg_building_material_pool+251285,8,5},1363756,765,1860,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_63 {QLCG_BUILDING_ITEM_GENERATED_BASE+133,QLCG_ITEM_DOOR,{"item_doors_door_63","海岸花藤木门",&item_meshes[133],{1.9,1.96,0.41},{-0.95,0,-0.205},{0.95,1.96,0.205},item_extension_2640_s,3,item_extension_2640_d,1,"house_2004","house_2004_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_2004_collision,6,0,qlcg_building_material_pool+252214,9,11},1376656,476,960,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_64 {QLCG_BUILDING_ITEM_GENERATED_BASE+134,QLCG_ITEM_DOOR,{"item_doors_door_64","海蓝嵌砖铜饰门",&item_meshes[134],{1.9,1.96,0.32},{-0.95,0,-0.16151},{0.95,1.96,0.16151},item_extension_2641_s,2,item_extension_2641_d,1,"house_2004","house_2004_door_1_mosaic",QLCG_BUILDING_ITEM,&item_doors_house_2004_collision,8,0,qlcg_building_material_pool+239255,20,17},1384288,2280,4896,2.2,2.2,0}
