/* 自动生成的公共建筑物品 */
static const float item_table_temple_0001_collision_scalars[]={
    0.25,-0.25,1.25,0,0.5,0.75,-0.75,-1.25,1,
};
static const uint8_t item_table_temple_0001_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{2,0,0,0,0,4,0},{5,0,0,0,3,4,0},{0,0,0,0,3,4,0},{1,0,0,0,3,4,0},
    {6,0,0,0,3,4,0},{7,0,0,0,3,4,0},{7,1,0,0,0,4,0},{3,6,8,0,0,4,0},{5,5,0,0,0,4,0},
    {0,5,0,0,0,4,0},{1,5,0,0,0,4,0},{6,5,0,0,0,4,0},
};
static const uint8_t item_table_temple_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,0,1,2,3,4,5,6,7,8,9,10,11,12,
};
static const QlcgBuildingColliderPool item_table_temple_0001_collision={item_table_temple_0001_collision_scalars,item_table_temple_0001_collision_boxes,item_table_temple_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13705_s[]={{"socket_surface_min",{-0.720989,0.52,-0.317951},{0,0,0,1},NULL,0},{"socket_surface_max",{0.720989,0.52,0.319351},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.48,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.48,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.72,0,-0.855},{0,0.342847,0,0.939391},NULL,0},{"socket_chair_04",{0,0,-0.855},{0,0,0,1},NULL,0},{"socket_chair_05",{0.72,0,-0.855},{0,-0.342847,0,0.939391},NULL,0},{"socket_chair_06",{-0.72,0,0.855},{0,0.939391,0,0.342847},NULL,0},{"socket_chair_07",{0,0,0.855},{0,1,0,0},NULL,0},{"socket_chair_08",{0.72,0,0.855},{0,-0.939391,0,0.342847},NULL,0}};
static const QlcgBuildingDraw item_extension_13705_d[]={{0,132,2}};
static const QlcgBuildingSocket item_extension_13713_s[]={{"socket_surface_min",{-0.789476,0.57,-0.374079},{0,0,0,1},NULL,0},{"socket_surface_max",{0.789476,0.57,0.375731},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.59,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.59,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.72,0,-0.9441},{0,0.320037,0,0.947405},NULL,0},{"socket_chair_04",{0,0,-0.9441},{0,0,0,1},NULL,0},{"socket_chair_05",{0.72,0,-0.9441},{0,-0.320037,0,0.947405},NULL,0},{"socket_chair_06",{-0.72,0,0.9441},{0,0.947405,0,0.320037},NULL,0},{"socket_chair_07",{0,0,0.9441},{0,1,0,0},NULL,0},{"socket_chair_08",{0.72,0,0.9441},{0,-0.947405,0,0.320037},NULL,0}};
static const QlcgBuildingDraw item_extension_13713_d[]={{0,246,2}};
#define ITEM_ROW_item_table_long_table_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+1043,QLCG_ITEM_TABLE,{"item_table_long_table_2","石案",&item_meshes[1040],{2.24,0.52,0.99},{-1.12,0,-0.495},{1.12,0.52,0.495},item_extension_13705_s,10,item_extension_13705_d,1,"temple_0001","temple_0001_room_1_canopy",QLCG_BUILDING_ITEM,&item_table_temple_0001_collision,8,0,qlcg_building_material_pool+63569,1,1},6970390,80,132,0,0,0}
#define ITEM_ROW_item_table_stone_table_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+1044,QLCG_ITEM_TABLE,{"item_table_stone_table_16","石案",&item_meshes[1041],{2.46,0.57,1.17},{-1.23,0,-0.5841},{1.23,0.57,0.5841},item_extension_13713_s,10,item_extension_13713_d,1,"temple_0001","temple_0001_room_1_palisade",QLCG_BUILDING_ITEM,&item_table_temple_0001_collision,13,0,qlcg_building_material_pool+222335,3,9},6971614,152,246,0,0,0}
