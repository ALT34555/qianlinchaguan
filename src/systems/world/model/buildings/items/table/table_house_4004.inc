/* 自动生成的公共建筑物品 */
static const float item_table_house_4004_collision_scalars[]={
    -1.25,0.25,0,0.75,-0.25,1.25,1,0.5,-0.75,
};
static const uint8_t item_table_house_4004_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{2,2,6,7,1,3,0},
    {1,1,3,1,2,3,0},{1,4,3,1,2,3,0},{8,2,1,7,2,3,0},
};
static const uint8_t item_table_house_4004_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_table_house_4004_collision={item_table_house_4004_collision_scalars,item_table_house_4004_collision_boxes,item_table_house_4004_collision_indices,0};
static const QlcgBuildingSocket item_extension_7167_s[]={{"socket_surface_min",{-1.279687,0.8325,-0.44989},{0,0,0,1},NULL,0},{"socket_surface_max",{1.279687,0.8325,0.44989},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.64,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.64,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.72,0,-0.81},{0,0.355381,0,0.934722},NULL,0},{"socket_chair_04",{0,0,-0.81},{0,0,0,1},NULL,0},{"socket_chair_05",{0.72,0,-0.81},{0,-0.355381,0,0.934722},NULL,0},{"socket_chair_06",{-0.72,0,0.81},{0,0.934722,0,0.355381},NULL,0},{"socket_chair_07",{0,0,0.81},{0,1,0,0},NULL,0},{"socket_chair_08",{0.72,0,0.81},{0,-0.934722,0,0.355381},NULL,0}};
static const QlcgBuildingDraw item_extension_7167_d[]={{0,144,0}};
static const QlcgBuildingSocket item_extension_7207_s[]={{"socket_surface_min",{-0.624847,0.8225,-0.28493},{0,0,0,1},NULL,0},{"socket_surface_max",{0.624847,0.8225,0.28493},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.985,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.985,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
static const QlcgBuildingSocket item_extension_7208_s[]={{"socket_surface_min",{-0.624847,0.8225,-0.239941},{0,0,0,1},NULL,0},{"socket_surface_max",{0.624847,0.8225,0.239941},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.985,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.985,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
#define ITEM_ROW_item_table_writing_desk_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+985,QLCG_ITEM_TABLE,{"item_table_writing_desk_5","绘图木案",&item_meshes[982],{2.56,0.83,0.9},{-1.28,0,-0.45},{1.28,0.8325,0.45},item_extension_7167_s,10,item_extension_7167_d,1,"house_4004","house_4004_room_1_chartroom_shelf_upright",QLCG_BUILDING_ITEM,&item_table_house_4004_collision,5,0,qlcg_building_material_pool+2,1,1},6819154,96,144,0,0,0}
#define ITEM_ROW_item_table_weighing_table_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+989,QLCG_ITEM_TABLE,{"item_table_weighing_table_2","称量案",&item_meshes[986],{1.25,0.82,0.57},{-0.625,0,-0.285},{0.625,0.8225,0.285},item_extension_7207_s,6,item_extension_7167_d,1,"house_4004","house_4004_room_2_harbor_office_shelf_upright",QLCG_BUILDING_ITEM,&item_table_house_4004_collision,3,0,qlcg_building_material_pool+2,1,6},6827722,96,144,0,0,0}
#define ITEM_ROW_item_table_wooden_table_31 {QLCG_BUILDING_ITEM_GENERATED_BASE+990,QLCG_ITEM_TABLE,{"item_table_wooden_table_31","木桌",&item_meshes[987],{1.25,0.82,0.48},{-0.625,0,-0.24},{0.625,0.8225,0.24},item_extension_7208_s,6,item_extension_7167_d,1,"house_4004","house_4004_room_2_harbor_office_shelf_upright",QLCG_BUILDING_ITEM,&item_table_house_4004_collision,3,0,qlcg_building_material_pool+2,1,6},6829162,96,144,0,0,0}
