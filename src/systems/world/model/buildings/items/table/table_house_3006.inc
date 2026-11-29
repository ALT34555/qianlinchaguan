/* 自动生成的公共建筑物品 */
static const float item_table_house_3006_collision_scalars[]={
    0.75,0.25,0,-0.25,-0.75,0.5,
};
static const uint8_t item_table_house_3006_collision_boxes[][7]={
    {0,1,1,1,2,0,0},{0,3,1,1,2,0,0},{4,2,1,5,2,0,0},{2,2,5,5,5,0,0},
};
static const uint8_t item_table_house_3006_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_table_house_3006_collision={item_table_house_3006_collision_scalars,item_table_house_3006_collision_boxes,item_table_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_5077_s[]={{"socket_surface_min",{-0.909778,0.69,-0.389905},{0,0,0,1},NULL,0},{"socket_surface_max",{0.909778,0.69,0.389905},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.27,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.27,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.75},{0,0.221897,0,0.97507},NULL,0},{"socket_chair_04",{0.36,0,-0.75},{0,-0.221897,0,0.97507},NULL,0},{"socket_chair_05",{-0.36,0,0.75},{0,0.97507,0,0.221897},NULL,0},{"socket_chair_06",{0.36,0,0.75},{0,-0.97507,0,0.221897},NULL,0}};
static const QlcgBuildingDraw item_extension_5077_d[]={{0,216,0}};
#define ITEM_ROW_item_table_wooden_table_28 {QLCG_BUILDING_ITEM_GENERATED_BASE+938,QLCG_ITEM_TABLE,{"item_table_wooden_table_28","木案",&item_meshes[936],{1.82,0.69,0.78},{-0.91,0,-0.39},{0.91,0.69,0.39},item_extension_5077_s,8,item_extension_5077_d,1,"house_3006","house_3006_yard_1_hat_court",QLCG_BUILDING_ITEM,&item_table_house_3006_collision,4,0,qlcg_building_material_pool+63537,2,1},6675106,144,216,0,0,0}
