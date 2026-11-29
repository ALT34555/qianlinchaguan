/* 自动生成的公共建筑物品 */
static const float item_table_tent_0006_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,1,
};
static const uint8_t item_table_tent_0006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,3,2,3,0},{2,2,3,3,1,3,0},{2,1,6,1,2,1,0},
    {3,4,3,1,2,1,0},{4,4,1,1,2,1,0},{5,4,1,1,2,1,0},{0,1,1,1,2,0,0},{0,4,1,1,2,0,0},
    {5,2,1,3,2,0,0},{2,2,3,3,3,0,0},
};
static const uint8_t item_table_tent_0006_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,
};
static const QlcgBuildingColliderPool item_table_tent_0006_collision={item_table_tent_0006_collision_scalars,item_table_tent_0006_collision_boxes,item_table_tent_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_14090_s[]={{"socket_surface_min",{-0.784808,0.494611,-0.354913},{0,0,0,1},NULL,0},{"socket_surface_max",{0.784808,0.494611,0.354913},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.145,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.145,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.720886},{0,0.229514,0,0.973305},NULL,0},{"socket_chair_04",{0.36,0,-0.720886},{0,-0.229514,0,0.973305},NULL,0},{"socket_chair_05",{-0.36,0,0.720886},{0,0.973305,0,0.229514},NULL,0},{"socket_chair_06",{0.36,0,0.720886},{0,-0.973305,0,0.229514},NULL,0}};
static const QlcgBuildingDraw item_extension_14090_d[]={{0,324,2}};
static const QlcgBuildingSocket item_extension_14098_s[]={{"socket_surface_min",{-0.170298,0.34026,-0.242215},{0,0,0,1},NULL,0},{"socket_surface_max",{0.170298,0.34026,0.242215},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.887403,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.887403,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.823605},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.823605},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_14098_d[]={{0,60,2}};
static const QlcgBuildingSocket item_extension_14104_s[]={{"socket_surface_min",{-0.969763,0.672206,-0.324921},{0,0,0,1},NULL,0},{"socket_surface_max",{0.969763,0.672206,0.324921},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.33,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.33,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.72},{0,0.229753,0,0.973249},NULL,0},{"socket_chair_04",{0.36,0,-0.72},{0,-0.229753,0,0.973249},NULL,0},{"socket_chair_05",{-0.36,0,0.72},{0,0.973249,0,0.229753},NULL,0},{"socket_chair_06",{0.36,0,0.72},{0,-0.973249,0,0.229753},NULL,0}};
#define ITEM_ROW_item_table_tea_table_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+1117,QLCG_ITEM_TABLE,{"item_table_tea_table_6","分茶矮案",&item_meshes[1114],{1.57,0.49,0.72},{-0.785,0,-0.360886},{0.785,0.494611,0.360886},item_extension_14090_s,8,item_extension_14090_d,1,"tent_0006","tent_0006_yard_1_roadside_tea",QLCG_BUILDING_ITEM,&item_table_tent_0006_collision,4,0,qlcg_building_material_pool+153,1,1},7650562,128,324,0,0,0}
#define ITEM_ROW_item_table_stone_table_21 {QLCG_BUILDING_ITEM_GENERATED_BASE+1122,QLCG_ITEM_TABLE,{"item_table_stone_table_21","棋石台",&item_meshes[1119],{1.05,0.34,0.93},{-0.527403,0,-0.463605},{0.527403,0.34026,0.463605},item_extension_14098_s,6,item_extension_14098_d,1,"tent_0006","tent_0006_yard_1_stone_go",QLCG_BUILDING_ITEM,&item_table_tent_0006_collision,4,0,qlcg_building_material_pool+27240,1,5},7659316,60,60,0,0,0}
#define ITEM_ROW_item_table_low_table_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+1127,QLCG_ITEM_TABLE,{"item_table_low_table_13","矮木案",&item_meshes[1124],{1.94,0.67,0.67},{-0.97,0,-0.334235},{0.97,0.672206,0.334235},item_extension_14104_s,8,item_extension_14090_d,1,"tent_0006","tent_0006_yard_1_hat_mending",QLCG_BUILDING_ITEM,&item_table_tent_0006_collision,4,0,qlcg_building_material_pool+153,1,9},7678144,128,324,0,0,0}
