/* 自动生成的公共建筑物品 */
static const float item_walls_house_3001_collision_scalars[]={
    3.25,0.25,0,2,-0.25,0.5,3.5,2.25,
};
static const uint8_t item_walls_house_3001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,3,7,0},
};
static const uint8_t item_walls_house_3001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_walls_house_3001_collision={item_walls_house_3001_collision_scalars,item_walls_house_3001_collision_boxes,item_walls_house_3001_collision_indices,0};
static const QlcgBuildingDraw item_extension_3622_d[]={{0,72,0}};
static const QlcgAdaptiveWallRun item_3622_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP}};
#define ITEM_ROW_item_walls_wall_30 {QLCG_BUILDING_ITEM_GENERATED_BASE+161,QLCG_ITEM_WALL,{"item_walls_wall_30","墙板",&item_meshes[161],{6.08,2.21,0.25},{-3.04,0,-0.125},{3.04,2.215,0.125},NULL,0,item_extension_3622_d,1,"house_3001","house_3001_room_2_loft_l2_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_3001_collision,4,0,qlcg_building_material_pool+253292,2,1},1599328,48,72,0,0,0,.wall_runs=item_3622_wall_runs,.wall_run_count=2}
