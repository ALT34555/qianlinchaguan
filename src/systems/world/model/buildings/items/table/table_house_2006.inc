/* 自动生成的公共建筑物品 */
static const float item_table_house_2006_collision_scalars[]={
    0.75,0.25,0,-0.25,-0.75,0.5,
};
static const uint8_t item_table_house_2006_collision_boxes[][7]={
    {0,1,1,1,2,0,0},{0,3,1,1,2,0,0},{4,2,1,5,2,0,0},{2,2,5,5,5,0,0},
};
static const uint8_t item_table_house_2006_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_table_house_2006_collision={item_table_house_2006_collision_scalars,item_table_house_2006_collision_boxes,item_table_house_2006_collision_indices,0};
static const QlcgBuildingSocket item_extension_3102_s[]={{"socket_surface_min",{-0.744818,0.69,-0.389905},{0,0,0,1},NULL,0},{"socket_surface_max",{0.744818,0.69,0.389905},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.105,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.105,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.75},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.75},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_3102_d[]={{0,216,0}};
#define ITEM_ROW_item_table_wooden_table_27 {QLCG_BUILDING_ITEM_GENERATED_BASE+899,QLCG_ITEM_TABLE,{"item_table_wooden_table_27","木案",&item_meshes[898],{1.49,0.69,0.78},{-0.745,0,-0.39},{0.745,0.69,0.39},item_extension_3102_s,6,item_extension_3102_d,1,"house_2006","house_2006_yard_1_hat_court",QLCG_BUILDING_ITEM,&item_table_house_2006_collision,4,0,qlcg_building_material_pool+63537,2,1},6550642,144,216,0,0,0}
