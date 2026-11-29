/* 自动生成的公共建筑物品 */
static const float item_table_flag_0001_collision_scalars[]={
    0.5,0.25,0,0.75,-0.25,-0.75,
};
static const uint8_t item_table_flag_0001_collision_boxes[][7]={
    {0,1,0,1,2,0,0},{1,3,1,1,2,0,0},{1,4,1,1,2,0,0},{1,5,1,1,2,0,0},{4,1,1,3,2,0,0},
    {5,4,1,1,2,0,0},{5,1,1,1,2,0,0},
};
static const uint8_t item_table_flag_0001_collision_indices[]={
    0,1,2,3,4,5,1,0,2,3,4,6,
};
static const QlcgBuildingColliderPool item_table_flag_0001_collision={item_table_flag_0001_collision_scalars,item_table_flag_0001_collision_boxes,item_table_flag_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_1_s[]={{"socket_surface_min",{-0.328737,0.467,-0.328737},{0,0,0,1},NULL,0},{"socket_surface_max",{0.328737,0.467,0.328737},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.9,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.9,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.9},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.9},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_1_d[]={{0,192,0}};
static const QlcgBuildingSocket item_extension_61_s[]={{"socket_surface_min",{-0.376797,0.41,-0.376797},{0,0,0,1},NULL,0},{"socket_surface_max",{0.376797,0.41,0.376797},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.89,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.89,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.89},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.89},{0,1,0,0},NULL,0}};
#define ITEM_ROW_item_table_log_table_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+681,QLCG_ITEM_TABLE,{"item_table_log_table_1","原木茶桌",&item_meshes[681],{1.08,0.47,1.08},{-0.54,0,-0.54},{0.54,0.467,0.54},item_extension_1_s,6,item_extension_1_d,1,"flag_0001","flag_0001_room_1_reed_shelter_split_trunk_tea_table",QLCG_BUILDING_ITEM,&item_table_flag_0001_collision,6,0,qlcg_building_material_pool+2719,1,1},5733520,68,192,0,0,0}
#define ITEM_ROW_item_table_log_table_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+703,QLCG_ITEM_TABLE,{"item_table_log_table_2","原木茶桌",&item_meshes[703],{1.06,0.41,1.06},{-0.53,0,-0.53},{0.53,0.41,0.53},item_extension_61_s,6,item_extension_1_d,1,"flag_0001","flag_0001_yard_1_tea_seats_large_log_table",QLCG_BUILDING_ITEM,&item_table_flag_0001_collision,6,0,qlcg_building_material_pool+2719,1,7},5926696,68,192,0,0,0}
