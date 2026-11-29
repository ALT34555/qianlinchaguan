/* 自动生成的公共建筑物品 */
static const float item_walls_house_0007_collision_scalars[]={
    2.75,0.25,0,2.25,-0.25,0.5,3,2.35,
};
static const uint8_t item_walls_house_0007_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,3,7,0},
};
static const uint8_t item_walls_house_0007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_walls_house_0007_collision={item_walls_house_0007_collision_scalars,item_walls_house_0007_collision_boxes,item_walls_house_0007_collision_indices,0};
static const QlcgBuildingDraw item_extension_435_d[]={{0,36,0}};
static const QlcgAdaptiveWallRun item_435_wall_runs[]={{0,36,QLCG_WALL_SHELL}};
#define ITEM_ROW_item_walls_wall_22 {QLCG_BUILDING_ITEM_GENERATED_BASE+27,QLCG_ITEM_WALL,{"item_walls_wall_22","墙板",&item_meshes[27],{5.44,2.22,0.15},{-2.72,0,-0.075},{2.72,2.225,0.075},NULL,0,item_extension_435_d,1,"house_0007","house_0007_room_1_velvet_rest_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_0007_collision,4,0,qlcg_building_material_pool+0,1,1},317128,24,36,0,0,0,.wall_runs=item_435_wall_runs,.wall_run_count=1}
