/* 自动生成的公共建筑物品 */
static const float item_doors_house_0007_collision_scalars[]={
    0.75,0,0.25,0.5,2,-0.25,1,1.75,-0.75,2.1,1.85,
};
static const uint8_t item_doors_house_0007_collision_boxes[][7]={
    {0,1,2,3,1,4,0},{5,1,0,3,1,4,0},{1,1,6,3,7,4,0},{0,5,2,2,1,4,0},{1,5,6,2,7,4,0},
    {8,2,2,2,4,9,0},{1,2,3,2,7,4,0},{0,2,2,2,1,7,0},{0,2,2,2,7,10,0},{8,5,2,2,4,9,0},
    {2,1,0,3,7,4,0},{8,2,2,2,7,4,0},
};
static const uint8_t item_doors_house_0007_collision_indices[]={
    0,1,2,3,1,4,5,6,7,8,0,1,9,10,11,
};
static const QlcgBuildingColliderPool item_doors_house_0007_collision={item_doors_house_0007_collision_scalars,item_doors_house_0007_collision_boxes,item_doors_house_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_496_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_496_d[]={{0,624,0}};
static const QlcgBuildingDraw item_extension_497_d[]={{0,732,0}};
static const QlcgBuildingDraw item_extension_498_d[]={{0,804,0}};
#define ITEM_ROW_item_doors_door_19 {QLCG_BUILDING_ITEM_GENERATED_BASE+33,QLCG_ITEM_DOOR,{"item_doors_door_19","竖枝麻布门",&item_meshes[33],{1.42,2.01,0.23},{-0.71,0,-0.116},{0.71,2.010824,0.116},item_extension_496_s,1,item_extension_496_d,1,"house_0007","house_0007_door_1_velvet_plank",QLCG_BUILDING_ITEM,&item_doors_house_0007_collision,3,0,qlcg_building_material_pool+253257,3,1},366532,248,624,1.42,2.01,0}
#define ITEM_ROW_item_doors_door_20 {QLCG_BUILDING_ITEM_GENERATED_BASE+34,QLCG_ITEM_DOOR,{"item_doors_door_20","嵌石斜枝门",&item_meshes[34],{1.42,2.01,0.27},{-0.71,0,-0.13722},{0.71,2.012758,0.13722},item_extension_496_s,1,item_extension_497_d,1,"house_0007","house_0007_door_1_facet_inlay",QLCG_BUILDING_ITEM,&item_doors_house_0007_collision,7,0,qlcg_building_material_pool+250917,1,4},370756,300,732,1.42,2.01,0}
#define ITEM_ROW_item_doors_door_21 {QLCG_BUILDING_ITEM_GENERATED_BASE+35,QLCG_ITEM_DOOR,{"item_doors_door_21","束苇系绳门",&item_meshes[35],{1.42,2.01,0.22},{-0.71,0,-0.1125},{0.71,2.013963,0.1125},item_extension_496_s,1,item_extension_498_d,1,"house_0007","house_0007_door_1_string_inlay",QLCG_BUILDING_ITEM,&item_doors_house_0007_collision,5,0,qlcg_building_material_pool+253260,3,11},375820,312,804,1.42,2.01,0}
