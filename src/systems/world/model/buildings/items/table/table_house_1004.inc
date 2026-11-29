/* 自动生成的公共建筑物品 */
static const float item_table_house_1004_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,-1.25,1.25,
};
static const uint8_t item_table_house_1004_collision_boxes[][7]={
    {0,1,0,0,2,1,0},{3,0,3,0,2,1,0},{0,4,0,0,2,1,0},{0,5,0,0,2,1,0},{4,0,0,1,2,1,0},
    {5,4,0,0,2,1,0},{5,0,0,0,2,1,0},{6,2,0,3,2,1,0},{7,0,0,0,2,1,0},{7,4,0,0,2,1,0},
    {1,2,0,3,2,1,0},{2,2,3,3,3,1,0},
};
static const uint8_t item_table_house_1004_collision_indices[]={
    0,1,2,3,4,5,6,5,7,8,9,10,11,
};
static const QlcgBuildingColliderPool item_table_house_1004_collision={item_table_house_1004_collision_scalars,item_table_house_1004_collision_boxes,item_table_house_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_1007_s[]={{"socket_surface_min",{-0.397998,0.65,-0.397998},{0,0,0,1},NULL,0},{"socket_surface_max",{0.397998,0.65,0.397998},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.91,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.91,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.91},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.91},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_1007_d[]={{0,96,0}};
static const QlcgBuildingSocket item_extension_1077_s[]={{"socket_surface_min",{-1.279687,0.78,-0.479883},{0,0,0,1},NULL,0},{"socket_surface_max",{1.279687,0.78,0.479883},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.64,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.64,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.72,0,-0.84},{0,0.346946,0,0.937885},NULL,0},{"socket_chair_04",{0,0,-0.84},{0,0,0,1},NULL,0},{"socket_chair_05",{0.72,0,-0.84},{0,-0.346946,0,0.937885},NULL,0},{"socket_chair_06",{-0.72,0,0.84},{0,0.937885,0,0.346946},NULL,0},{"socket_chair_07",{0,0,0.84},{0,1,0,0},NULL,0},{"socket_chair_08",{0.72,0,0.84},{0,-0.937885,0,0.346946},NULL,0}};
static const QlcgBuildingDraw item_extension_1077_d[]={{0,108,0}};
#define ITEM_ROW_item_table_stone_table_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+777,QLCG_ITEM_TABLE,{"item_table_stone_table_2","石桌",&item_meshes[777],{1.1,0.65,1.1},{-0.55,0,-0.55},{0.55,0.65,0.55},item_extension_1007_s,6,item_extension_1007_d,1,"house_1004","house_1004_room_1_terrace",QLCG_BUILDING_ITEM,&item_table_house_1004_collision,6,0,qlcg_building_material_pool+94,1,1},6195898,34,96,0,0,0}
#define ITEM_ROW_item_table_writing_desk_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+790,QLCG_ITEM_TABLE,{"item_table_writing_desk_2","绘图木桌",&item_meshes[790],{2.56,0.78,0.96},{-1.28,0,-0.48},{1.28,0.78,0.48},item_extension_1077_s,10,item_extension_1077_d,1,"house_1004","house_1004_room_1_chartroom",QLCG_BUILDING_ITEM,&item_table_house_1004_collision,7,0,qlcg_building_material_pool+1875,2,7},6234022,72,108,0,0,0}
