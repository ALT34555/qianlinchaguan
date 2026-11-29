/* 自动生成的公共建筑物品 */
static const float item_table_house_4007_collision_scalars[]={
    0.25,0.75,0,-0.25,-0.75,0.5,1.25,-1.25,
};
static const uint8_t item_table_house_4007_collision_boxes[][7]={
    {0,0,1,0,2,1,0},{0,3,1,0,2,1,0},{4,2,0,5,2,1,0},{4,0,0,0,2,1,0},{4,3,0,0,2,1,0},
    {1,0,0,0,2,1,0},{1,3,0,0,2,1,0},{6,0,0,0,0,1,0},{6,3,0,0,0,1,0},{7,2,0,5,0,1,0},
    {2,2,5,5,0,1,0},
};
static const uint8_t item_table_house_4007_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,
};
static const QlcgBuildingColliderPool item_table_house_4007_collision={item_table_house_4007_collision_scalars,item_table_house_4007_collision_boxes,item_table_house_4007_collision_indices,0};
static const QlcgBuildingSocket item_extension_8781_s[]={{"socket_surface_min",{-0.629846,0.8415,-0.329919},{0,0,0,1},NULL,0},{"socket_surface_max",{0.629846,0.8415,0.329919},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.99,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.99,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_8781_d[]={{0,144,0}};
static const QlcgBuildingSocket item_extension_8928_s[]={{"socket_surface_min",{-1.054742,0.8015,-0.384906},{0,0,0,1},NULL,0},{"socket_surface_max",{1.054742,0.8015,0.384906},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.415,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.415,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.745},{0,0.223172,0,0.974779},NULL,0},{"socket_chair_04",{0.36,0,-0.745},{0,-0.223172,0,0.974779},NULL,0},{"socket_chair_05",{-0.36,0,0.745},{0,0.974779,0,0.223172},NULL,0},{"socket_chair_06",{0.36,0,0.745},{0,-0.974779,0,0.223172},NULL,0}};
#define ITEM_ROW_item_table_wooden_table_32 {QLCG_BUILDING_ITEM_GENERATED_BASE+997,QLCG_ITEM_TABLE,{"item_table_wooden_table_32","木案",&item_meshes[994],{1.26,0.84,0.66},{-0.63,0,-0.33},{0.63,0.8415,0.33},item_extension_8781_s,6,item_extension_8781_d,1,"house_4007","house_4007_room_1_tone_registry_lapped_table_end",QLCG_BUILDING_ITEM,&item_table_house_4007_collision,3,0,qlcg_building_material_pool+270,2,1},6836698,96,144,0,0,0}
#define ITEM_ROW_item_table_wooden_table_33 {QLCG_BUILDING_ITEM_GENERATED_BASE+1000,QLCG_ITEM_TABLE,{"item_table_wooden_table_33","木案",&item_meshes[997],{2.11,0.8,0.77},{-1.055,0,-0.385},{1.055,0.8015,0.385},item_extension_8928_s,8,item_extension_8781_d,1,"house_4007","house_4007_yard_2_lantern_concert_lapped_table_end",QLCG_BUILDING_ITEM,&item_table_house_4007_collision,8,0,qlcg_building_material_pool+270,2,4},6840658,96,144,0,0,0}
