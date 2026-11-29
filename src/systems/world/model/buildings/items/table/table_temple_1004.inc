/* 自动生成的公共建筑物品 */
static const float item_table_temple_1004_collision_scalars[]={
    -1,0,0.5,1,0.75,0.85,
};
static const uint8_t item_table_temple_1004_collision_boxes[][7]={
    {0,1,2,3,1,4,0},{3,1,2,3,1,4,0},{1,1,2,3,4,5,0},{1,1,3,2,1,4,0},
};
static const uint8_t item_table_temple_1004_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_table_temple_1004_collision={item_table_temple_1004_collision_scalars,item_table_temple_1004_collision_boxes,item_table_temple_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_13975_s[]={{"socket_surface_min",{-1.272588,0.86,-0.689689},{0,0,0,1},NULL,0},{"socket_surface_max",{1.272588,0.86,0.689689},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.79,0,-0.36},{0,0.633573,0,0.773683},NULL,0},{"socket_chair_02",{-1.79,0,0.36},{0,0.773683,0,0.633573},NULL,0},{"socket_chair_03",{1.79,0,-0.36},{0,-0.633573,0,0.773683},NULL,0},{"socket_chair_04",{1.79,0,0.36},{0,-0.773683,0,0.633573},NULL,0},{"socket_chair_05",{-0.72,0,-1.135},{0,0.278903,0,0.960319},NULL,0},{"socket_chair_06",{0,0,-1.135},{0,0,0,1},NULL,0},{"socket_chair_07",{0.72,0,-1.135},{0,-0.278903,0,0.960319},NULL,0},{"socket_chair_08",{-0.72,0,1.135},{0,0.960319,0,0.278903},NULL,0},{"socket_chair_09",{0,0,1.135},{0,1,0,0},NULL,0},{"socket_chair_10",{0.72,0,1.135},{0,-0.960319,0,0.278903},NULL,0}};
static const QlcgBuildingDraw item_extension_13975_d[]={{0,540,2}};
static const QlcgBuildingSocket item_extension_13981_s[]={{"socket_surface_min",{-0.813261,0.63,-0.336209},{0,0,0,1},NULL,0},{"socket_surface_max",{0.813261,0.63,0.336209},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.255,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.255,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.73},{0,0.227078,0,0.973876},NULL,0},{"socket_chair_04",{0.36,0,-0.73},{0,-0.227078,0,0.973876},NULL,0},{"socket_chair_05",{-0.36,0,0.73},{0,0.973876,0,0.227078},NULL,0},{"socket_chair_06",{0.36,0,0.73},{0,-0.973876,0,0.227078},NULL,0}};
static const QlcgBuildingDraw item_extension_13981_d[]={{0,180,2}};
#define ITEM_ROW_item_table_table_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1085,QLCG_ITEM_TABLE,{"item_table_table_1","议图案",&item_meshes[1082],{2.86,0.86,1.55},{-1.43,0,-0.775},{1.43,0.86,0.775},item_extension_13975_s,12,item_extension_13975_d,1,"temple_1004","temple_1004_yard_1_relief_table",QLCG_BUILDING_ITEM,&item_table_temple_1004_collision,3,0,qlcg_building_material_pool+234879,8,1},7087714,336,540,0,0,0}
#define ITEM_ROW_item_table_stone_table_20 {QLCG_BUILDING_ITEM_GENERATED_BASE+1089,QLCG_ITEM_TABLE,{"item_table_stone_table_20","授带石案",&item_meshes[1086],{1.79,0.63,0.74},{-0.895,0,-0.37},{0.895,0.63,0.37},item_extension_13981_s,8,item_extension_13981_d,1,"temple_1004","temple_1004_yard_1_sash_court",QLCG_BUILDING_ITEM,&item_table_temple_1004_collision,1,0,qlcg_building_material_pool+213438,4,4},7102834,112,180,0,0,0}
