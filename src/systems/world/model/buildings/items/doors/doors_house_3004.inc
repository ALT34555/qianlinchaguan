/* 自动生成的公共建筑物品 */
static const float item_doors_house_3004_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,1.75,1.85,1.5,
};
static const uint8_t item_doors_house_3004_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,8,3,0},{5,4,0,0,2,3,0},
    {2,4,7,0,8,3,0},{0,0,1,0,0,8,0},{5,0,0,0,0,8,0},{2,0,7,0,8,9,0},{5,0,0,0,8,9,0},
    {1,0,0,0,8,9,0},{0,0,0,0,8,9,0},{0,4,1,0,8,3,0},{5,4,0,0,8,3,0},{4,0,0,0,8,9,0},
    {4,0,0,0,10,8,0},{5,0,0,0,10,8,0},{1,0,0,0,10,8,0},
};
static const uint8_t item_doors_house_3004_collision_indices[]={
    0,1,2,3,1,4,5,6,7,8,1,4,5,9,10,11,12,13,14,15,16,9,1,4,
    1,4,5,10,17,
};
static const QlcgBuildingColliderPool item_doors_house_3004_collision={item_doors_house_3004_collision_scalars,item_doors_house_3004_collision_boxes,item_doors_house_3004_collision_indices,0};
static const QlcgBuildingSocket item_extension_4441_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4441_d[]={{0,4104,0}};
static const QlcgBuildingDraw item_extension_4442_d[]={{0,2148,0}};
static const QlcgBuildingSocket item_extension_4443_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_0d2fd2a07ab68aa1",{-0.7,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_c8189ba9531df427",{0.5,1.81,0.2},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_4443_d[]={{0,1320,0}};
static const QlcgBuildingSocket item_extension_4444_s[]={{"socket_light_house_2",{-0.48,1.60824,0.08171},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4444_d[]={{0,5328,0}};
static const QlcgBuildingSocket item_extension_4501_s[]={{"socket_light_house_2",{0.77,1.62224,0.04614},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4501_d[]={{0,5436,0}};
#define ITEM_ROW_item_doors_door_84 {QLCG_BUILDING_ITEM_GENERATED_BASE+194,QLCG_ITEM_DOOR,{"item_doors_door_84","铜铆橄榄木门",&item_meshes[194],{1.9,1.96,0.13},{-0.95,0,-0.0665},{0.95,1.96,0.0665},item_extension_4441_s,1,item_extension_4441_d,1,"house_3004","house_3004_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_3004_collision,4,0,qlcg_building_material_pool+243040,26,1},2189860,1588,4104,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_85 {QLCG_BUILDING_ITEM_GENERATED_BASE+195,QLCG_ITEM_DOOR,{"item_doors_door_85","海纹青铜盾门",&item_meshes[195],{1.9,1.96,0.18},{-0.95,0,-0.0875},{0.95,1.96,0.0875},item_extension_4441_s,1,item_extension_4442_d,1,"house_3004","house_3004_door_1_shield",QLCG_BUILDING_ITEM,&item_doors_house_3004_collision,6,0,qlcg_building_material_pool+251285,12,5},2217124,957,2148,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_86 {QLCG_BUILDING_ITEM_GENERATED_BASE+196,QLCG_ITEM_DOOR,{"item_doors_door_86","海岸花藤木门",&item_meshes[196],{1.9,1.96,0.41},{-0.95,0,-0.205},{0.95,1.96,0.205},item_extension_4443_s,3,item_extension_4443_d,1,"house_3004","house_3004_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_3004_collision,6,0,qlcg_building_material_pool+251297,12,11},2232904,716,1320,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_87 {QLCG_BUILDING_ITEM_GENERATED_BASE+197,QLCG_ITEM_DOOR,{"item_doors_door_87","海蓝嵌砖铜饰门",&item_meshes[197],{1.9,1.96,0.32},{-0.95,0,-0.16151},{0.95,1.96,0.16151},item_extension_4444_s,2,item_extension_4444_d,1,"house_3004","house_3004_door_1_mosaic",QLCG_BUILDING_ITEM,&item_doors_house_3004_collision,8,0,qlcg_building_material_pool+239255,28,17},2244136,2568,5328,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_88 {QLCG_BUILDING_ITEM_GENERATED_BASE+200,QLCG_ITEM_DOOR,{"item_doors_door_88","白陶蓝带港灯门",&item_meshes[200],{1.9,1.96,0.28},{-0.95,0,-0.13766},{0.95,1.96,0.13766},item_extension_4501_s,2,item_extension_4501_d,1,"house_3004","house_3004_door_1_port_lantern",QLCG_BUILDING_ITEM,&item_doors_house_3004_collision,5,0,qlcg_building_material_pool+231463,36,25},2288488,2124,5436,2.2,2.2,0}
