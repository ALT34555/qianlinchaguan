/* 自动生成的公共建筑物品 */
static const float item_table_flag_1001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_table_flag_1001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_table_flag_1001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_table_flag_1001_collision={item_table_flag_1001_collision_scalars,item_table_flag_1001_collision_boxes,item_table_flag_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_89_s[]={{"socket_surface_min",{-0.195131,0.498,-0.195131},{0,0,0,1},NULL,0},{"socket_surface_max",{0.195131,0.498,0.195131},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.72,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.72,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_89_d[]={{0,96,0}};
#define ITEM_ROW_item_table_tea_table_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+709,QLCG_ITEM_TABLE,{"item_table_tea_table_2","矮茶几",&item_meshes[709],{0.58,0.5,0.58},{-0.29,0,-0.29},{0.29,0.498,0.29},item_extension_89_s,6,item_extension_89_d,1,"flag_1001","flag_1001_room_1_side_bench_low_tea_stand",QLCG_BUILDING_ITEM,&item_table_flag_1001_collision,3,0,qlcg_building_material_pool+60,1,1},5934628,34,96,0,0,0}
