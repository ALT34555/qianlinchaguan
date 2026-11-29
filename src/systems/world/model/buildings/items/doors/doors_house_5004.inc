/* 自动生成的公共建筑物品 */
static const float item_doors_house_5004_collision_scalars[]={
    0.25,-0.25,0.75,0,2,-0.75,1,0.5,1.75,1.85,1.5,
};
static const uint8_t item_doors_house_5004_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,1,0,0,3,4,0},{3,3,6,7,8,4,0},{3,0,7,0,2,6,0},{5,0,0,0,3,8,0},
    {2,0,0,0,3,8,0},{3,0,7,0,0,6,0},{3,1,6,0,8,4,0},{5,0,0,0,8,9,0},{2,0,0,0,8,9,0},
    {0,0,0,0,8,9,0},{5,0,0,0,0,8,0},{2,0,0,0,0,8,0},{0,3,2,7,8,4,0},{5,3,0,7,8,4,0},
    {1,0,0,0,10,8,0},
};
static const uint8_t item_doors_house_5004_collision_indices[]={
    0,1,2,3,4,5,0,1,2,6,4,5,0,1,7,8,9,10,11,12,13,14,15,4,
    0,1,5,0,1,2,5,4,
};
static const QlcgBuildingColliderPool item_doors_house_5004_collision={item_doors_house_5004_collision_scalars,item_doors_house_5004_collision_boxes,item_doors_house_5004_collision_indices,0};
static const QlcgBuildingSocket item_extension_10917_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_10917_d[]={{0,4500,0}};
static const QlcgBuildingDraw item_extension_10918_d[]={{0,1380,0}};
static const QlcgBuildingSocket item_extension_10919_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_0d2fd2a07ab68aa1",{-0.7,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_c8189ba9531df427",{0.5,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_10919_d[]={{0,1716,0}};
static const QlcgBuildingSocket item_extension_10920_s[]={{"socket_light_house_2",{-0.48,1.60824,0.08171},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_10920_d[]={{0,5724,0}};
static const QlcgBuildingSocket item_extension_10992_s[]={{"socket_light_house_2",{0.77,1.62224,0.04614},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_10992_d[]={{0,5832,0}};
#define ITEM_ROW_item_doors_door_133 {QLCG_BUILDING_ITEM_GENERATED_BASE+301,QLCG_ITEM_DOOR,{"item_doors_door_133","铜铆橄榄木门",&item_meshes[301],{1.9,1.96,0.23},{-0.95,0,-0.11475},{0.95,1.96,0.11475},item_extension_10917_s,1,item_extension_10917_d,1,"house_5004","house_5004_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_5004_collision,6,0,qlcg_building_material_pool+243040,32,1},3978736,1852,4500,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_134 {QLCG_BUILDING_ITEM_GENERATED_BASE+302,QLCG_ITEM_DOOR,{"item_doors_door_134","青铜护板木门",&item_meshes[302],{1.9,1.96,0.23},{-0.95,0,-0.11475},{0.95,1.96,0.11475},item_extension_10917_s,1,item_extension_10918_d,1,"house_5004","house_5004_door_1_shield",QLCG_BUILDING_ITEM,&item_doors_house_5004_collision,6,0,qlcg_building_material_pool+249864,16,7},4009960,816,1380,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_135 {QLCG_BUILDING_ITEM_GENERATED_BASE+303,QLCG_ITEM_DOOR,{"item_doors_door_135","海岸花藤木门",&item_meshes[303],{1.9,1.96,0.41},{-0.95,0,-0.205},{0.95,1.96,0.205},item_extension_10919_s,3,item_extension_10919_d,1,"house_5004","house_5004_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_5004_collision,8,0,qlcg_building_material_pool+248387,20,13},4022512,980,1716,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_136 {QLCG_BUILDING_ITEM_GENERATED_BASE+304,QLCG_ITEM_DOOR,{"item_doors_door_136","海蓝嵌砖铜饰门",&item_meshes[304],{1.9,1.96,0.32},{-0.95,0,-0.16151},{0.95,1.96,0.16151},item_extension_10920_s,2,item_extension_10920_d,1,"house_5004","house_5004_door_1_mosaic",QLCG_BUILDING_ITEM,&item_doors_house_5004_collision,7,0,qlcg_building_material_pool+239255,37,21},4037704,2832,5724,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_137 {QLCG_BUILDING_ITEM_GENERATED_BASE+305,QLCG_ITEM_DOOR,{"item_doors_door_137","白陶蓝带港灯门",&item_meshes[305],{1.9,1.96,0.28},{-0.95,0,-0.13766},{0.95,1.96,0.13766},item_extension_10992_s,2,item_extension_10992_d,1,"house_5004","house_5004_door_1_port_lantern",QLCG_BUILDING_ITEM,&item_doors_house_5004_collision,5,0,qlcg_building_material_pool+231463,45,28},4083136,2388,5832,2.2,2.2,0}
