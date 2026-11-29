/* 自动生成的公共建筑物品 */
static const float item_doors_house_4003_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,2.25,1,1.75,-0.75,0.75,
    1.5,
};
static const uint8_t item_doors_house_4003_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{5,2,0,6,3,7,0},{2,2,8,6,9,7,0},
    {1,2,0,6,3,7,0},{10,0,0,0,2,3,0},{1,0,0,0,2,3,0},{11,0,0,0,2,3,0},{1,4,0,0,3,7,0},
    {1,0,0,0,9,7,0},{2,0,6,0,2,12,0},{2,0,6,0,2,9,0},
};
static const uint8_t item_doors_house_4003_collision_indices[]={
    0,1,2,3,4,5,6,1,2,3,4,7,8,9,10,11,6,1,2,3,4,7,8,5,
    12,
};
static const QlcgBuildingColliderPool item_doors_house_4003_collision={item_doors_house_4003_collision_scalars,item_doors_house_4003_collision_boxes,item_doors_house_4003_collision_indices,0};
static const QlcgBuildingSocket item_extension_6586_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6586_d[]={{0,3720,0}};
static const QlcgBuildingDraw item_extension_6587_d[]={{0,3528,0}};
static const QlcgBuildingDraw item_extension_6588_d[]={{0,3252,0},{3252,36,2},{3288,96,0},{3384,96,2},{3480,468,0}};
static const QlcgBuildingSocket item_extension_6589_s[]={{"socket_light_house_2",{0.952,1.896,0.113},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6589_d[]={{0,4992,0}};
static const QlcgBuildingSocket item_extension_6663_s[]={{"socket_light_house_2",{0.77,1.72224,0.08864},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6663_d[]={{0,5268,0}};
#define ITEM_ROW_item_doors_door_102 {QLCG_BUILDING_ITEM_GENERATED_BASE+237,QLCG_ITEM_DOOR,{"item_doors_door_102","铜铆棕木双开门",&item_meshes[237],{2.2,2.2,0.25},{-1.1,0,-0.12625},{1.1,2.2,0.12625},item_extension_6586_s,1,item_extension_6586_d,1,"house_4003","house_4003_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_4003_collision,6,0,qlcg_building_material_pool+248547,16,1},2758336,1504,3720,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_103 {QLCG_BUILDING_ITEM_GENERATED_BASE+238,QLCG_ITEM_DOOR,{"item_doors_door_103","素铜棕木双开门",&item_meshes[238],{2.2,2.2,0.25},{-1.1,0,-0.12625},{1.1,2.2,0.12625},item_extension_6586_s,1,item_extension_6587_d,1,"house_4003","house_4003_door_1_bone",QLCG_BUILDING_ITEM,&item_doors_house_4003_collision,6,0,qlcg_building_material_pool+248567,16,1},2783824,1572,3528,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_104 {QLCG_BUILDING_ITEM_GENERATED_BASE+239,QLCG_ITEM_DOOR,{"item_doors_door_104","椰叶编环门",&item_meshes[239],{2.2,2.2,0.28},{-1.1,0,-0.139},{1.1,2.2,0.139},item_extension_6586_s,1,item_extension_6588_d,5,"house_4003","house_4003_door_1_leaf",QLCG_BUILDING_ITEM,&item_doors_house_4003_collision,6,0,qlcg_building_material_pool+248587,20,1},2809744,2058,3948,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_105 {QLCG_BUILDING_ITEM_GENERATED_BASE+240,QLCG_ITEM_DOOR,{"item_doors_door_105","蓝陶镶嵌门",&item_meshes[240],{2.2,2.2,0.42},{-1.1,0,-0.209},{1.1,2.2,0.209},item_extension_6589_s,2,item_extension_6589_d,1,"house_4003","house_4003_door_1_inlaid",QLCG_BUILDING_ITEM,&item_doors_house_4003_collision,10,0,qlcg_building_material_pool+238810,34,7},2842336,2472,4992,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_106 {QLCG_BUILDING_ITEM_GENERATED_BASE+241,QLCG_ITEM_DOOR,{"item_doors_door_106","青釉铜灯木门",&item_meshes[241],{2.2,2.2,0.36},{-1.1,0,-0.18016},{1.1,2.2,0.18016},item_extension_6663_s,2,item_extension_6663_d,1,"house_4003","house_4003_door_1_copper_lantern",QLCG_BUILDING_ITEM,&item_doors_house_4003_collision,9,0,qlcg_building_material_pool+245621,23,17},2881984,2184,5268,2.2,2.2,0}
