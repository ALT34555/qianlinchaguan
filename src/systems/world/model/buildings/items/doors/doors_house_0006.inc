/* 自动生成的公共建筑物品 */
static const float item_doors_house_0006_collision_scalars[]={
    -0.25,0.25,0.75,0,2,-0.75,1.75,1.85,0.5,1.5,1,
};
static const uint8_t item_doors_house_0006_collision_boxes[][7]={
    {0,1,2,1,3,4,0},{0,0,2,1,3,4,0},{5,1,1,1,6,7,0},{0,0,2,1,6,4,0},{3,1,8,1,6,4,0},
    {2,1,1,1,3,6,0},{2,0,1,1,3,6,0},{2,1,1,1,6,7,0},{2,0,1,1,6,7,0},{3,1,8,1,3,4,0},
    {2,1,1,1,8,9,0},{5,1,1,1,1,9,0},{2,0,1,1,3,4,0},{5,0,1,1,3,4,0},{3,1,10,1,6,4,0},
    {3,0,10,1,6,4,0},
};
static const uint8_t item_doors_house_0006_collision_indices[]={
    0,1,2,3,4,5,6,7,8,1,3,9,4,6,8,10,11,0,12,13,14,15,
};
static const QlcgBuildingColliderPool item_doors_house_0006_collision={item_doors_house_0006_collision_scalars,item_doors_house_0006_collision_boxes,item_doors_house_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_431_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_431_d[]={{0,840,0},{840,6,2}};
static const QlcgBuildingDraw item_extension_432_d[]={{0,1008,0}};
static const QlcgBuildingDraw item_extension_433_d[]={{0,30,2},{30,180,0}};
#define ITEM_ROW_item_doors_door_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+24,QLCG_ITEM_DOOR,{"item_doors_door_16","麻扎杂竹门",&item_meshes[24],{1.47,1.9,0.19},{-0.732727,0,-0.095413},{0.732727,1.901922,0.095413},item_extension_431_s,1,item_extension_431_d,2,"house_0006","house_0006_door_1_bamboo_slats",QLCG_BUILDING_ITEM,&item_doors_house_0006_collision,9,0,qlcg_building_material_pool+253338,2,1},302824,312,846,1.47,1.9,0}
#define ITEM_ROW_item_doors_door_17 {QLCG_BUILDING_ITEM_GENERATED_BASE+25,QLCG_ITEM_DOOR,{"item_doors_door_17","劈木绳提门",&item_meshes[25],{1.47,1.9,0.17},{-0.732727,0,-0.08722},{0.732727,1.90273,0.08722},item_extension_431_s,1,item_extension_432_d,1,"house_0006","house_0006_door_1_twin_rings",QLCG_BUILDING_ITEM,&item_doors_house_0006_collision,8,0,qlcg_building_material_pool+253316,2,10},308260,456,1008,1.47,1.9,0}
#define ITEM_ROW_item_doors_door_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+26,QLCG_ITEM_DOOR,{"item_doors_door_18","旧蓑悬门",&item_meshes[26],{1.53,1.96,0.14},{-0.76514,0,-0.069865},{0.76514,1.96175,0.069865},item_extension_431_s,1,item_extension_433_d,2,"house_0006","house_0006_door_1_jade_diamond",QLCG_BUILDING_ITEM,&item_doors_house_0006_collision,5,0,qlcg_building_material_pool+253146,3,18},315748,80,210,1.53,1.96,0}
