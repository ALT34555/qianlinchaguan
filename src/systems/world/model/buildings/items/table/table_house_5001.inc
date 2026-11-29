/* 自动生成的公共建筑物品 */
static const float item_table_house_5001_collision_scalars[]={
    0.25,0,0.5,-0.25,-0.75,0.75,
};
static const uint8_t item_table_house_5001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},{4,0,0,0,1,2,0},{4,3,0,0,1,2,0},
    {5,0,0,0,1,2,0},{5,3,0,0,1,2,0},{1,1,2,2,0,2,0},
};
static const uint8_t item_table_house_5001_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_table_house_5001_collision={item_table_house_5001_collision_scalars,item_table_house_5001_collision_boxes,item_table_house_5001_collision_indices,0};
static const QlcgBuildingSocket item_extension_9299_s[]={{"socket_surface_min",{-0.48988,0.4275,-0.259937},{0,0,0,1},NULL,0},{"socket_surface_max",{0.48988,0.4275,0.259937},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.85,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.85,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_9299_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_9386_s[]={{"socket_surface_min",{-0.889783,0.47,-0.383906},{0,0,0,1},NULL,0},{"socket_surface_max",{0.889783,0.47,0.383906},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.25,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.25,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.744},{0,0.223429,0,0.97472},NULL,0},{"socket_chair_04",{0.36,0,-0.744},{0,-0.223429,0,0.97472},NULL,0},{"socket_chair_05",{-0.36,0,0.744},{0,0.97472,0,0.223429},NULL,0},{"socket_chair_06",{0.36,0,0.744},{0,-0.97472,0,0.223429},NULL,0}};
static const QlcgBuildingDraw item_extension_9386_d[]={{0,180,0}};
#define ITEM_ROW_item_table_tea_table_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+1002,QLCG_ITEM_TABLE,{"item_table_tea_table_5","茶几",&item_meshes[999],{0.98,0.43,0.52},{-0.49,0,-0.26},{0.49,0.4275,0.26},item_extension_9299_s,6,item_extension_9299_d,1,"house_5001","house_5001_room_1_parlor_tea_stand_board",QLCG_BUILDING_ITEM,&item_table_house_5001_collision,3,0,qlcg_building_material_pool+20,1,1},6843178,72,108,0,0,0}
#define ITEM_ROW_item_table_folding_table_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1005,QLCG_ITEM_TABLE,{"item_table_folding_table_1","木桌",&item_meshes[1002],{1.78,0.47,0.77},{-0.89,0,-0.384},{0.89,0.47,0.384},item_extension_9386_s,8,item_extension_9386_d,1,"house_5001","house_5001_yard_1_paper_vats_trestle",QLCG_BUILDING_ITEM,&item_table_house_5001_collision,5,0,qlcg_building_material_pool+8,1,4},6845830,120,180,0,0,0}
