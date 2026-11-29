/* 自动生成的公共建筑物品 */
static const float item_table_house_4003_collision_scalars[]={
    -0.75,0.25,0,0.75,-0.25,0.5,
};
static const uint8_t item_table_house_4003_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{3,1,1,1,2,3,0},{3,4,1,1,2,3,0},{2,2,5,5,5,3,0},
};
static const uint8_t item_table_house_4003_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_table_house_4003_collision={item_table_house_4003_collision_scalars,item_table_house_4003_collision_boxes,item_table_house_4003_collision_indices,0};
static const QlcgBuildingSocket item_extension_6355_s[]={{"socket_surface_min",{-0.85979,0.7725,-0.314923},{0,0,0,1},NULL,0},{"socket_surface_max",{0.85979,0.7725,0.314923},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.22,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.22,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.36,0,-0.72},{0,0.229753,0,0.973249},NULL,0},{"socket_chair_04",{0.36,0,-0.72},{0,-0.229753,0,0.973249},NULL,0},{"socket_chair_05",{-0.36,0,0.72},{0,0.973249,0,0.229753},NULL,0},{"socket_chair_06",{0.36,0,0.72},{0,-0.973249,0,0.229753},NULL,0}};
static const QlcgBuildingDraw item_extension_6355_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_6683_s[]={{"socket_surface_min",{-0.704828,0.7725,-0.294928},{0,0,0,1},NULL,0},{"socket_surface_max",{0.704828,0.7725,0.294928},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.065,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.065,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
#define ITEM_ROW_item_table_wooden_table_30 {QLCG_BUILDING_ITEM_GENERATED_BASE+965,QLCG_ITEM_TABLE,{"item_table_wooden_table_30","量物木桌",&item_meshes[962],{1.72,0.77,0.63},{-0.86,0,-0.315},{0.86,0.7725,0.315},item_extension_6355_s,8,item_extension_6355_d,1,"house_4003","house_4003_room_1_terrace_shelf_upright",QLCG_BUILDING_ITEM,&item_table_house_4003_collision,5,0,qlcg_building_material_pool+20,1,1},6735034,72,108,0,0,0}
#define ITEM_ROW_item_table_writing_desk_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+973,QLCG_ITEM_TABLE,{"item_table_writing_desk_4","记账木案",&item_meshes[970],{1.41,0.77,0.59},{-0.705,0,-0.295},{0.705,0.7725,0.295},item_extension_6683_s,6,item_extension_6355_d,1,"house_4003","house_4003_room_1_water_records_shelf_upright",QLCG_BUILDING_ITEM,&item_table_house_4003_collision,5,0,qlcg_building_material_pool+20,1,1},6778474,72,108,0,0,0}
