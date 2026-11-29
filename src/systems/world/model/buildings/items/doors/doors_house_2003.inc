/* 自动生成的公共建筑物品 */
static const float item_doors_house_2003_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,2.25,1,1.75,-0.75,0.75,
    1.5,
};
static const uint8_t item_doors_house_2003_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{5,2,0,6,3,7,0},{2,2,8,6,9,7,0},
    {1,2,0,6,3,7,0},{10,0,0,0,2,3,0},{1,0,0,0,2,3,0},{11,0,0,0,2,3,0},{2,0,6,0,2,12,0},
    {1,4,0,0,3,7,0},{1,0,0,0,9,7,0},
};
static const uint8_t item_doors_house_2003_collision_indices[]={
    0,1,2,3,4,5,6,1,2,3,4,7,8,5,9,6,1,2,3,4,7,8,10,11,
    9,
};
static const QlcgBuildingColliderPool item_doors_house_2003_collision={item_doors_house_2003_collision_scalars,item_doors_house_2003_collision_boxes,item_doors_house_2003_collision_indices,0};
static const QlcgBuildingSocket item_extension_2429_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2429_d[]={{0,3468,0}};
static const QlcgBuildingDraw item_extension_2431_d[]={{0,3252,0},{3252,36,2},{3288,96,0},{3384,96,2}};
static const QlcgBuildingSocket item_extension_2432_s[]={{"socket_light_house_2",{0.952,1.896,0.113},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2432_d[]={{0,4380,0}};
#define ITEM_ROW_item_doors_door_57 {QLCG_BUILDING_ITEM_GENERATED_BASE+120,QLCG_ITEM_DOOR,{"item_doors_door_57","铜铆棕木双开门",&item_meshes[120],{2.2,2.2,0.24},{-1.1,0,-0.121133},{1.1,2.2,0.121133},item_extension_2429_s,1,item_extension_2429_d,1,"house_2003","house_2003_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_2003_collision,6,0,qlcg_building_material_pool+245621,12,1},1210552,1336,3468,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_58 {QLCG_BUILDING_ITEM_GENERATED_BASE+121,QLCG_ITEM_DOOR,{"item_doors_door_58","兽角骨饰木门",&item_meshes[121],{2.2,2.2,0.34},{-1.1,0,-0.17},{1.1,2.2,0.17},item_extension_2429_s,1,item_extension_2429_d,1,"house_2003","house_2003_door_1_bone",QLCG_BUILDING_ITEM,&item_doors_house_2003_collision,9,0,qlcg_building_material_pool+250694,13,7},1233520,1489,3468,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_59 {QLCG_BUILDING_ITEM_GENERATED_BASE+122,QLCG_ITEM_DOOR,{"item_doors_door_59","椰叶编环门",&item_meshes[122],{2.2,2.2,0.26},{-1.1,0,-0.130526},{1.1,2.2,0.130526},item_extension_2429_s,1,item_extension_2431_d,4,"house_2003","house_2003_door_1_leaf",QLCG_BUILDING_ITEM,&item_doors_house_2003_collision,6,0,qlcg_building_material_pool+247363,15,1},1258324,1746,3480,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_60 {QLCG_BUILDING_ITEM_GENERATED_BASE+123,QLCG_ITEM_DOOR,{"item_doors_door_60","蓝陶镶嵌门",&item_meshes[123],{2.2,2.2,0.42},{-1.1,0,-0.209},{1.1,2.2,0.209},item_extension_2432_s,2,item_extension_2432_d,1,"house_2003","house_2003_door_1_inlaid",QLCG_BUILDING_ITEM,&item_doors_house_2003_collision,10,0,qlcg_building_material_pool+238810,18,16},1286236,2064,4380,2.2,2.2,0}
