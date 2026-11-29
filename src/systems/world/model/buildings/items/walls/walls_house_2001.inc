/* 自动生成的公共建筑物品 */
static const float item_walls_house_2001_collision_scalars[]={
    2.75,0.25,0,1.75,-0.25,0.5,3.25,2,-3.25,
};
static const uint8_t item_walls_house_2001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{1,2,6,5,3,7,0},{8,2,1,5,3,7,0},
};
static const uint8_t item_walls_house_2001_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_walls_house_2001_collision={item_walls_house_2001_collision_scalars,item_walls_house_2001_collision_boxes,item_walls_house_2001_collision_indices,0};
static const QlcgBuildingDraw item_extension_1937_d[]={{0,72,0}};
static const QlcgAdaptiveWallRun item_1937_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP}};
#define ITEM_ROW_item_walls_wall_124 {QLCG_BUILDING_ITEM_GENERATED_BASE+511,QLCG_ITEM_WALL,{"item_walls_wall_124","墙板",&item_meshes[511],{6.2,1.98,0.24},{-3.1,0,-0.12},{3.1,1.98,0.12},NULL,0,item_extension_1937_d,1,"house_2001","house_2001_room_2_loft_l2_wall_north",QLCG_BUILDING_ITEM,&item_walls_house_2001_collision,5,0,qlcg_building_material_pool+253292,2,1},5029270,48,72,0,0,0,.wall_runs=item_1937_wall_runs,.wall_run_count=2}
