/* 自动生成的公共建筑物品 */
static const float item_table_flag_3001_collision_scalars[]={
    1.25,0.25,0.5,-0.25,-1.25,0,-0.75,0.75,1,
};
static const uint8_t item_table_flag_3001_collision_boxes[][7]={
    {0,1,1,1,1,2,0},{0,3,1,1,1,2,0},{4,5,1,2,1,2,0},{6,5,1,2,5,2,0},{5,5,2,2,1,2,0},
    {7,5,1,2,5,2,0},{0,1,1,1,7,8,0},{0,3,1,1,7,8,0},{4,5,1,2,7,8,0},{6,5,1,2,5,8,0},
    {5,5,2,2,7,8,0},{7,5,1,2,5,8,0},{7,1,1,1,5,8,0},{7,3,1,1,5,8,0},{3,5,7,2,5,8,0},
};
static const uint8_t item_table_flag_3001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,6,7,8,
};
static const QlcgBuildingColliderPool item_table_flag_3001_collision={item_table_flag_3001_collision_scalars,item_table_flag_3001_collision_boxes,item_table_flag_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_351_s[]={{"socket_surface_min",{-1.10473,0.486,-0.313927},{0,0,0,1},NULL,0},{"socket_surface_max",{1.10473,0.486,0.285927},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.465,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.465,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.72},{0,0.229753,0,0.973249},NULL,0},{"socket_chair_04",{0.36,0,-0.72},{0,-0.229753,0,0.973249},NULL,0},{"socket_chair_05",{-0.36,0,0.72},{0,0.973249,0,0.229753},NULL,0},{"socket_chair_06",{0.36,0,0.72},{0,-0.973249,0,0.229753},NULL,0}};
static const QlcgBuildingDraw item_extension_351_d[]={{0,108,0},{108,72,2}};
static const QlcgBuildingSocket item_extension_352_s[]={{"socket_surface_min",{-1.02475,0.945,-0.434894},{0,0,0,1},NULL,0},{"socket_surface_max",{1.02475,0.945,0.434894},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.385,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.385,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.795},{0,0.211005,0,0.977485},NULL,0},{"socket_chair_04",{0.36,0,-0.795},{0,-0.211005,0,0.977485},NULL,0},{"socket_chair_05",{-0.36,0,0.795},{0,0.977485,0,0.211005},NULL,0},{"socket_chair_06",{0.36,0,0.795},{0,-0.977485,0,0.211005},NULL,0}};
static const QlcgBuildingDraw item_extension_352_d[]={{0,180,0}};
static const QlcgBuildingSocket item_extension_356_s[]={{"socket_surface_min",{-1.06474,0.89,-0.464886},{0,0,0,1},NULL,0},{"socket_surface_max",{1.06474,0.89,0.464886},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.425,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.425,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.825},{0,0.20428,0,0.978913},NULL,0},{"socket_chair_04",{0.36,0,-0.825},{0,-0.20428,0,0.978913},NULL,0},{"socket_chair_05",{-0.36,0,0.825},{0,0.978913,0,0.20428},NULL,0},{"socket_chair_06",{0.36,0,0.825},{0,-0.978913,0,0.20428},NULL,0}};
static const QlcgBuildingDraw item_extension_356_d[]={{0,72,0}};
#define ITEM_ROW_item_table_low_table_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+716,QLCG_ITEM_TABLE,{"item_table_low_table_1","矮木案",&item_meshes[716],{2.21,0.49,0.63},{-1.105,0,-0.314},{1.105,0.486,0.314},item_extension_351_s,8,item_extension_351_d,2,"flag_3001","flag_3001_yard_2_assembly_low_speaking_table",QLCG_BUILDING_ITEM,&item_table_flag_3001_collision,6,0,qlcg_building_material_pool+1873,2,1},5946796,120,180,0,0,0}
#define ITEM_ROW_item_table_wooden_table_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+717,QLCG_ITEM_TABLE,{"item_table_wooden_table_1","木案",&item_meshes[717],{2.05,0.94,0.87},{-1.025,0,-0.435},{1.025,0.945,0.435},item_extension_352_s,8,item_extension_352_d,1,"flag_3001","flag_3001_yard_2_assembly_registry_table",QLCG_BUILDING_ITEM,&item_table_flag_3001_collision,6,0,qlcg_building_material_pool+8,1,7},5948596,120,180,0,0,0}
#define ITEM_ROW_item_table_weighing_table_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+718,QLCG_ITEM_TABLE,{"item_table_weighing_table_1","称量案",&item_meshes[718],{2.13,0.89,0.93},{-1.065,0,-0.465},{1.065,0.89,0.465},item_extension_356_s,8,item_extension_356_d,1,"flag_3001","flag_3001_yard_2_depot_weighing_counter",QLCG_BUILDING_ITEM,&item_table_flag_3001_collision,6,0,qlcg_building_material_pool+129,1,13},5950396,48,72,0,0,0}
