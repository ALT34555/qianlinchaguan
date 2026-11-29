/* 自动生成的公共建筑物品 */
static const float item_walls_house_1004_collision_scalars[]={
    3.25,0.25,0,2.25,-0.25,0.5,3.5,2,
};
static const uint8_t item_walls_house_1004_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,7,3,0},
};
static const uint8_t item_walls_house_1004_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_walls_house_1004_collision={item_walls_house_1004_collision_scalars,item_walls_house_1004_collision_boxes,item_walls_house_1004_collision_indices,0};
static const QlcgBuildingDraw item_extension_966_d[]={{0,72,0}};
static const QlcgAdaptiveWallRun item_966_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_FOOT}};
#define ITEM_ROW_item_walls_wall_86 {QLCG_BUILDING_ITEM_GENERATED_BASE+508,QLCG_ITEM_WALL,{"item_walls_wall_86","墙板",&item_meshes[508],{6.44,2.16,0.38},{-3.22,0,-0.19},{3.22,2.16,0.19},NULL,0,item_extension_966_d,1,"house_1004","house_1004_room_1_living_wall_north",QLCG_BUILDING_ITEM,&item_walls_house_1004_collision,4,0,qlcg_building_material_pool+9245,2,1},5023342,48,72,0,0,0,.wall_runs=item_966_wall_runs,.wall_run_count=2}
