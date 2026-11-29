/* 自动生成的公共建筑物品 */
static const float item_table_house_1003_collision_scalars[]={
    -0.75,0.25,0,0.75,-0.25,-1.25,0.5,1.25,
};
static const uint8_t item_table_house_1003_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,6,2,3,0},{7,1,1,1,2,3,0},{7,4,1,1,2,3,0},
    {3,2,1,6,2,3,0},{2,2,6,6,6,3,0},
};
static const uint8_t item_table_house_1003_collision_indices[]={
    0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_table_house_1003_collision={item_table_house_1003_collision_scalars,item_table_house_1003_collision_boxes,item_table_house_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_892_s[]={{"socket_surface_min",{-1.199707,0.74,-0.399902},{0,0,0,1},NULL,0},{"socket_surface_max",{1.199707,0.74,0.399902},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.56,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.56,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{-0.72,0,-0.76},{0,0.370167,0,0.928965},NULL,0},{"socket_chair_04",{0,0,-0.76},{0,0,0,1},NULL,0},{"socket_chair_05",{0.72,0,-0.76},{0,-0.370167,0,0.928965},NULL,0},{"socket_chair_06",{-0.72,0,0.76},{0,0.928965,0,0.370167},NULL,0},{"socket_chair_07",{0,0,0.76},{0,1,0,0},NULL,0},{"socket_chair_08",{0.72,0,0.76},{0,-0.928965,0,0.370167},NULL,0}};
static const QlcgBuildingDraw item_extension_892_d[]={{0,108,0}};
#define ITEM_ROW_item_table_writing_desk_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+761,QLCG_ITEM_TABLE,{"item_table_writing_desk_1","记录木桌",&item_meshes[761],{2.4,0.74,0.8},{-1.2,0,-0.4},{1.2,0.74,0.4},item_extension_892_s,10,item_extension_892_d,1,"house_1003","house_1003_room_1_records",QLCG_BUILDING_ITEM,&item_table_house_1003_collision,7,0,qlcg_building_material_pool+51832,2,1},6157330,72,108,0,0,0}
