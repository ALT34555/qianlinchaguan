/* 自动生成的公共建筑物品 */
static const float item_doors_house_4004_collision_scalars[]={
    0.25,-0.25,0.75,0,2,-0.75,1,0.5,1.75,1.85,1.5,
};
static const uint8_t item_doors_house_4004_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,1,0,0,3,4,0},{3,3,6,7,8,4,0},{0,0,2,0,3,8,0},{5,0,0,0,3,8,0},
    {3,0,7,0,0,8,0},{2,0,0,0,3,8,0},{3,1,6,0,8,4,0},{5,0,0,0,8,9,0},{2,0,0,0,8,9,0},
    {0,0,0,0,8,9,0},{0,3,2,7,8,4,0},{5,3,0,7,8,4,0},{1,0,0,0,10,8,0},
};
static const uint8_t item_doors_house_4004_collision_indices[]={
    0,1,2,3,4,0,1,2,5,4,6,0,1,7,8,9,10,11,12,13,4,0,1,6,
    0,1,2,6,4,
};
static const QlcgBuildingColliderPool item_doors_house_4004_collision={item_doors_house_4004_collision_scalars,item_doors_house_4004_collision_boxes,item_doors_house_4004_collision_indices,0};
static const QlcgBuildingSocket item_extension_7078_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_7078_d[]={{0,4284,0}};
static const QlcgBuildingDraw item_extension_7079_d[]={{0,1164,0}};
static const QlcgBuildingSocket item_extension_7080_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_0d2fd2a07ab68aa1",{-0.7,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_c8189ba9531df427",{0.5,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_7080_d[]={{0,1500,0}};
static const QlcgBuildingSocket item_extension_7081_s[]={{"socket_light_house_2",{-0.48,1.60824,0.08171},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_7081_d[]={{0,5508,0}};
static const QlcgBuildingSocket item_extension_7153_s[]={{"socket_light_house_2",{0.77,1.62224,0.04614},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_7153_d[]={{0,5616,0}};
#define ITEM_ROW_item_doors_door_107 {QLCG_BUILDING_ITEM_GENERATED_BASE+244,QLCG_ITEM_DOOR,{"item_doors_door_107","铜铆橄榄木门",&item_meshes[244],{1.9,1.96,0.17},{-0.95,0,-0.08375},{0.95,1.96,0.08375},item_extension_7078_s,1,item_extension_7078_d,1,"house_4004","house_4004_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_4004_collision,5,0,qlcg_building_material_pool+243040,28,1},2920888,1708,4284,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_108 {QLCG_BUILDING_ITEM_GENERATED_BASE+245,QLCG_ITEM_DOOR,{"item_doors_door_108","青铜护板木门",&item_meshes[245],{1.9,1.96,0.17},{-0.95,0,-0.08575},{0.95,1.96,0.08575},item_extension_7078_s,1,item_extension_7079_d,1,"house_4004","house_4004_door_1_shield",QLCG_BUILDING_ITEM,&item_doors_house_4004_collision,6,0,qlcg_building_material_pool+249864,12,6},2949952,672,1164,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_109 {QLCG_BUILDING_ITEM_GENERATED_BASE+246,QLCG_ITEM_DOOR,{"item_doors_door_109","海岸花藤木门",&item_meshes[246],{1.9,1.96,0.41},{-0.95,0,-0.205},{0.95,1.96,0.205},item_extension_7080_s,3,item_extension_7080_d,1,"house_4004","house_4004_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_4004_collision,6,0,qlcg_building_material_pool+248387,16,12},2960344,836,1500,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_110 {QLCG_BUILDING_ITEM_GENERATED_BASE+247,QLCG_ITEM_DOOR,{"item_doors_door_110","海蓝嵌砖铜饰门",&item_meshes[247],{1.9,1.96,0.32},{-0.95,0,-0.16151},{0.95,1.96,0.16151},item_extension_7081_s,2,item_extension_7081_d,1,"house_4004","house_4004_door_1_mosaic",QLCG_BUILDING_ITEM,&item_doors_house_4004_collision,7,0,qlcg_building_material_pool+239255,33,18},2973376,2688,5508,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_111 {QLCG_BUILDING_ITEM_GENERATED_BASE+248,QLCG_ITEM_DOOR,{"item_doors_door_111","白陶蓝带港灯门",&item_meshes[248],{1.9,1.96,0.28},{-0.95,0,-0.13766},{0.95,1.96,0.13766},item_extension_7153_s,2,item_extension_7153_d,1,"house_4004","house_4004_door_1_port_lantern",QLCG_BUILDING_ITEM,&item_doors_house_4004_collision,5,0,qlcg_building_material_pool+231463,41,25},3016648,2244,5616,2.2,2.2,0}
