/* 自动生成的公共建筑物品 */
static const float item_walls_house_1007_collision_scalars[]={
    3.5,0.25,0.5,0,2.5,3.25,-0.25,2.25,-3.75,3.75,
};
static const uint8_t item_walls_house_1007_collision_boxes[][7]={
    {0,1,2,1,3,4,0},{5,6,1,1,3,4,0},{6,3,5,2,3,4,0},{3,3,0,2,7,4,0},{8,1,1,1,7,4,0},
    {9,1,1,1,7,4,0},{8,1,1,1,3,4,0},
};
static const uint8_t item_walls_house_1007_collision_indices[]={
    0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_walls_house_1007_collision={item_walls_house_1007_collision_scalars,item_walls_house_1007_collision_boxes,item_walls_house_1007_collision_indices,0};
static const QlcgBuildingDraw item_extension_1529_d[]={{0,216,0}};
static const QlcgAdaptiveWallRun item_1529_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_TOP},{108,36,QLCG_WALL_FOOT},{144,36,QLCG_WALL_LEFT},{180,36,QLCG_WALL_RIGHT}};
#define ITEM_ROW_item_walls_wall_108 {QLCG_BUILDING_ITEM_GENERATED_BASE+510,QLCG_ITEM_WALL,{"item_walls_wall_108","墙板",&item_meshes[510],{7.21,2.58,0.31},{-3.603,0,-0.145},{3.603,2.58,0.163},NULL,0,item_extension_1529_d,1,"house_1007","house_1007_room_1_velvet_rest_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_1007_collision,7,0,qlcg_building_material_pool+253066,4,1},5027110,144,216,0,0,0,.wall_runs=item_1529_wall_runs,.wall_run_count=6}
