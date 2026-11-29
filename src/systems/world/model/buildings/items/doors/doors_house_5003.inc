/* 自动生成的公共建筑物品 */
static const float item_doors_house_5003_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,2.25,1,1.75,-0.75,0.75,
    1.5,
};
static const uint8_t item_doors_house_5003_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{5,2,0,6,3,7,0},{2,2,8,6,9,7,0},
    {1,2,0,6,3,7,0},{10,0,0,0,2,3,0},{1,0,0,0,2,3,0},{11,0,0,0,2,3,0},{1,4,0,0,3,7,0},
    {1,0,0,0,9,7,0},{2,0,6,0,2,12,0},{2,0,6,0,2,9,0},
};
static const uint8_t item_doors_house_5003_collision_indices[]={
    0,1,2,3,4,5,6,1,2,3,4,7,8,9,10,11,6,1,2,3,4,7,8,5,
    12,
};
static const QlcgBuildingColliderPool item_doors_house_5003_collision={item_doors_house_5003_collision_scalars,item_doors_house_5003_collision_boxes,item_doors_house_5003_collision_indices,0};
static const QlcgBuildingSocket item_extension_10174_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_10174_d[]={{0,3936,0}};
static const QlcgBuildingDraw item_extension_10175_d[]={{0,3744,0}};
static const QlcgBuildingDraw item_extension_10176_d[]={{0,3252,0},{3252,36,2},{3288,96,0},{3384,96,2},{3480,684,0}};
static const QlcgBuildingSocket item_extension_10177_s[]={{"socket_light_house_2",{0.952,1.896,0.113},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_10177_d[]={{0,5208,0}};
static const QlcgBuildingSocket item_extension_10251_s[]={{"socket_light_house_2",{0.77,1.72224,0.08864},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_10251_d[]={{0,5484,0}};
#define ITEM_ROW_item_doors_door_128 {QLCG_BUILDING_ITEM_GENERATED_BASE+296,QLCG_ITEM_DOOR,{"item_doors_door_128","铜铆棕木双开门",&item_meshes[296],{2.2,2.2,0.31},{-1.1,0,-0.15725},{1.1,2.2,0.15725},item_extension_10174_s,1,item_extension_10174_d,1,"house_5003","house_5003_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_5003_collision,6,0,qlcg_building_material_pool+248547,20,1},3807544,1648,3936,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_129 {QLCG_BUILDING_ITEM_GENERATED_BASE+297,QLCG_ITEM_DOOR,{"item_doors_door_129","素铜棕木双开门",&item_meshes[297],{2.2,2.2,0.31},{-1.1,0,-0.15725},{1.1,2.2,0.15725},item_extension_10174_s,1,item_extension_10175_d,1,"house_5003","house_5003_door_1_bone",QLCG_BUILDING_ITEM,&item_doors_house_5003_collision,6,0,qlcg_building_material_pool+248567,20,1},3835192,1716,3744,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_130 {QLCG_BUILDING_ITEM_GENERATED_BASE+298,QLCG_ITEM_DOOR,{"item_doors_door_130","椰叶编环门",&item_meshes[298],{2.2,2.2,0.31},{-1.1,0,-0.15725},{1.1,2.2,0.15725},item_extension_10174_s,1,item_extension_10176_d,5,"house_5003","house_5003_door_1_leaf",QLCG_BUILDING_ITEM,&item_doors_house_5003_collision,6,0,qlcg_building_material_pool+247363,23,1},3863272,2202,4164,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_131 {QLCG_BUILDING_ITEM_GENERATED_BASE+299,QLCG_ITEM_DOOR,{"item_doors_door_131","蓝陶镶嵌门",&item_meshes[299],{2.2,2.2,0.42},{-1.1,0,-0.209},{1.1,2.2,0.209},item_extension_10177_s,2,item_extension_10177_d,1,"house_5003","house_5003_door_1_inlaid",QLCG_BUILDING_ITEM,&item_doors_house_5003_collision,10,0,qlcg_building_material_pool+238810,38,7},3898024,2616,5208,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_132 {QLCG_BUILDING_ITEM_GENERATED_BASE+300,QLCG_ITEM_DOOR,{"item_doors_door_132","青釉铜灯木门",&item_meshes[300],{2.2,2.2,0.36},{-1.1,0,-0.18016},{1.1,2.2,0.18016},item_extension_10251_s,2,item_extension_10251_d,1,"house_5003","house_5003_door_1_copper_lantern",QLCG_BUILDING_ITEM,&item_doors_house_5003_collision,9,0,qlcg_building_material_pool+245621,27,17},3939832,2328,5484,2.2,2.2,0}
