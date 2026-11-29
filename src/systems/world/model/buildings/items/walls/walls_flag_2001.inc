/* 自动生成的公共建筑物品 */
static const float item_walls_flag_2001_collision_scalars[]={
    3.75,0.25,0,0.75,-0.25,0.5,
};
static const uint8_t item_walls_flag_2001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},
};
static const uint8_t item_walls_flag_2001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_walls_flag_2001_collision={item_walls_flag_2001_collision_scalars,item_walls_flag_2001_collision_boxes,item_walls_flag_2001_collision_indices,0};
static const QlcgBuildingDraw item_extension_159_d[]={{0,108,0}};
static const QlcgAdaptiveWallRun item_159_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_FOOT}};
#define ITEM_ROW_item_walls_courtyard_wall_47 {QLCG_BUILDING_ITEM_GENERATED_BASE+487,QLCG_ITEM_WALL,{"item_walls_courtyard_wall_47","院墙",&item_meshes[487],{7.91,0.84,0.32},{-3.955,0,-0.1625},{3.955,0.84,0.1625},NULL,0,item_extension_159_d,1,"flag_2001","flag_2001_yard_1_workbench_courtyard_wall_base",QLCG_BUILDING_ITEM,&item_walls_flag_2001_collision,3,0,qlcg_building_material_pool+111756,2,1},4886170,72,108,0,0,0,.wall_runs=item_159_wall_runs,.wall_run_count=3}
