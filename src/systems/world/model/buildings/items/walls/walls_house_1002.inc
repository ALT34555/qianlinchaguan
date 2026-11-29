/* 自动生成的公共建筑物品 */
static const float item_walls_house_1002_collision_scalars[]={
    3.25,0.25,0,2.25,-0.25,0.5,3.75,2.5,-3.75,
};
static const uint8_t item_walls_house_1002_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{1,2,6,5,3,7,0},{8,4,1,1,3,7,0},
};
static const uint8_t item_walls_house_1002_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_walls_house_1002_collision={item_walls_house_1002_collision_scalars,item_walls_house_1002_collision_boxes,item_walls_house_1002_collision_indices,0};
static const QlcgBuildingDraw item_extension_663_d[]={{0,108,0}};
static const QlcgAdaptiveWallRun item_663_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_FOOT}};
#define ITEM_ROW_item_walls_wall_81 {QLCG_BUILDING_ITEM_GENERATED_BASE+506,QLCG_ITEM_WALL,{"item_walls_wall_81","墙板",&item_meshes[506],{7,2.46,0.32},{-3.5,0,-0.16},{3.5,2.46,0.16},NULL,0,item_extension_663_d,1,"house_1002","house_1002_room_1_main_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_1002_collision,5,0,qlcg_building_material_pool+323,3,1},5021902,72,108,0,0,0,.wall_runs=item_663_wall_runs,.wall_run_count=3}
