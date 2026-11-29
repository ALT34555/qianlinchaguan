/* 自动生成的公共建筑物品 */
static const float item_doors_house_1005_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,1.5,2.1,-0.75,-1,0.75,
    1,1.75,
};
static const uint8_t item_doors_house_1005_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,3,8,0},{9,0,0,0,2,3,0},
    {2,4,7,0,3,8,0},{10,0,6,0,3,8,0},{1,0,0,0,2,3,0},{11,0,0,0,2,3,0},{12,0,6,0,3,8,0},
    {2,0,6,0,13,3,0},{2,0,6,0,2,13,0},{5,4,0,0,2,3,0},{5,4,0,0,3,8,0},{9,2,0,6,13,3,0},
    {11,2,0,6,13,3,0},{1,4,0,0,3,8,0},{4,4,0,0,3,8,0},{0,2,0,6,13,3,0},
};
static const uint8_t item_doors_house_1005_collision_indices[]={
    0,1,2,3,4,1,2,5,6,7,8,9,10,11,1,12,13,14,15,16,17,18,
};
static const QlcgBuildingColliderPool item_doors_house_1005_collision={item_doors_house_1005_collision_scalars,item_doors_house_1005_collision_boxes,item_doors_house_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_1301_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1301_d[]={{0,816,0}};
static const QlcgBuildingDraw item_extension_1302_d[]={{0,1380,0}};
static const QlcgBuildingSocket item_extension_1303_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_2219d29a241acd1c",{-0.7,1.91,0.2375},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_2851711198aad4c5",{0.5,1.91,0.2375},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_1303_d[]={{0,504,0}};
#define ITEM_ROW_item_doors_door_36 {QLCG_BUILDING_ITEM_GENERATED_BASE+67,QLCG_ITEM_DOOR,{"item_doors_door_36","木板门",&item_meshes[67],{2.06,2.12,0.26},{-1.03,0,-0.13},{1.03,2.12,0.13},item_extension_1301_s,1,item_extension_1301_d,1,"house_1005","house_1005_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_1005_collision,4,0,qlcg_building_material_pool+253326,2,1},562432,408,816,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_37 {QLCG_BUILDING_ITEM_GENERATED_BASE+68,QLCG_ITEM_DOOR,{"item_doors_door_37","悬挂盾牌的木板门",&item_meshes[68],{2.06,2.12,0.32},{-1.03,0,-0.16},{1.03,2.12,0.16},item_extension_1301_s,1,item_extension_1302_d,1,"house_1005","house_1005_door_1_shield",QLCG_BUILDING_ITEM,&item_doors_house_1005_collision,10,0,qlcg_building_material_pool+252905,6,5},568960,623,1380,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_38 {QLCG_BUILDING_ITEM_GENERATED_BASE+69,QLCG_ITEM_DOOR,{"item_doors_door_38","悬挂植物装饰的门",&item_meshes[69],{2.06,2.12,0.49},{-1.03,0,-0.2425},{1.03,2.12,0.2425},item_extension_1303_s,3,item_extension_1303_d,1,"house_1005","house_1005_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_1005_collision,8,0,qlcg_building_material_pool+57629,1,15},579196,320,504,2.2,2.2,0}
