/* 自动生成的公共建筑物品 */
static const float item_pendant_house_1005_collision_scalars[]={
    0.25,0,1,-0.25,0.5,0.75,
};
static const uint8_t item_pendant_house_1005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{0,0,0,0,1,5,0},{0,3,0,0,1,5,0},
    {3,1,0,4,1,5,0},
};
static const uint8_t item_pendant_house_1005_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_pendant_house_1005_collision={item_pendant_house_1005_collision_scalars,item_pendant_house_1005_collision_boxes,item_pendant_house_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_1138_s[]={{"socket_light_house_2",{0,0.39,0.23},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1138_d[]={{0,420,0}};
static const QlcgBuildingSocket item_extension_1228_s[]={{"socket_light_house_1",{0,0.215,0.16},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1228_d[]={{0,288,0}};
#define ITEM_ROW_item_lighting_lantern_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+58,QLCG_ITEM_LIGHT,{"item_lighting_lantern_1","灯笼",&item_meshes[58],{0.4,0.97,0.42},{-0.199722,0,-0.21},{0.199722,0.97,0.21},item_extension_1138_s,1,item_extension_1138_d,1,"house_1005","house_1005_room_1_main_hanging_lantern",QLCG_BUILDING_ITEM,&item_pendant_house_1005_collision,3,0,qlcg_building_material_pool+217575,2,1},515392,155,420,0,0,0,.subtype=QLCG_ITEM_PENDANT}
#define ITEM_ROW_item_lighting_lantern_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+62,QLCG_ITEM_LIGHT,{"item_lighting_lantern_3","灯笼",&item_meshes[62],{0.28,0.81,0.32},{-0.138564,0,-0.16},{0.138564,0.805,0.16},item_extension_1228_s,1,item_extension_1228_d,1,"house_1005","house_1005_room_1_tea_tea_lantern",QLCG_BUILDING_ITEM,&item_pendant_house_1005_collision,3,0,qlcg_building_material_pool+253179,3,4},529720,104,288,0,0,0,.subtype=QLCG_ITEM_PENDANT}
