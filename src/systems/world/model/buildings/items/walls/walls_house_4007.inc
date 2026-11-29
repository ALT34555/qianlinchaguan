/* 自动生成的公共建筑物品 */
static const float item_walls_house_4007_collision_scalars[]={
    3.5,0.25,0.5,0,2.5,3.25,-0.25,2.25,-3.25,3,2,-3.75,
};
static const uint8_t item_walls_house_4007_collision_boxes[][7]={
    {0,1,2,1,3,4,0},{5,6,1,1,3,4,0},{6,3,5,2,3,4,0},{3,6,0,1,7,4,0},{8,1,1,1,7,4,0},
    {3,1,9,1,10,4,0},{0,1,2,1,7,4,0},{11,1,1,1,7,4,0},{11,1,1,1,3,4,0},{5,1,1,1,3,4,0},
    {3,3,0,2,7,4,0},
};
static const uint8_t item_walls_house_4007_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,1,2,10,
};
static const QlcgBuildingColliderPool item_walls_house_4007_collision={item_walls_house_4007_collision_scalars,item_walls_house_4007_collision_boxes,item_walls_house_4007_collision_indices,0};
static const QlcgBuildingDraw item_extension_8197_d[]={{0,288,0}};
static const QlcgAdaptiveWallRun item_8197_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_TOP},{108,36,QLCG_WALL_TOP},{144,36,QLCG_WALL_TOP},{180,36,QLCG_WALL_FOOT},{216,36,QLCG_WALL_LEFT},{252,36,QLCG_WALL_RIGHT}};
static const QlcgBuildingDraw item_extension_8957_d[]={{0,180,0}};
static const QlcgAdaptiveWallRun item_8957_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_FOOT},{108,36,QLCG_WALL_LEFT},{144,36,QLCG_WALL_RIGHT}};
#define ITEM_ROW_item_walls_wall_226 {QLCG_BUILDING_ITEM_GENERATED_BASE+512,QLCG_ITEM_WALL,{"item_walls_wall_226","墙板",&item_meshes[512],{7.21,2.58,0.39},{-3.603,0,-0.145},{3.603,2.58,0.2425},NULL,0,item_extension_8197_d,1,"house_4007","house_4007_room_1_string_study_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_4007_collision,9,0,qlcg_building_material_pool+252821,6,1},5029990,192,288,0,0,0,.wall_runs=item_8197_wall_runs,.wall_run_count=8}
#define ITEM_ROW_item_walls_wall_235 {QLCG_BUILDING_ITEM_GENERATED_BASE+513,QLCG_ITEM_WALL,{"item_walls_wall_235","墙板",&item_meshes[513],{6.2,2.56,0.26},{-3.1,0,-0.13},{3.1,2.564,0.13},NULL,0,item_extension_8957_d,1,"house_4007","house_4007_room_4_observation_tower_l3_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_4007_collision,4,0,qlcg_building_material_pool+3375,2,10},5032870,120,180,0,0,0,.wall_runs=item_8957_wall_runs,.wall_run_count=5}
