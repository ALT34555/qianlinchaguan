/* 自动生成的公共建筑物品 */
static const float item_walls_house_5006_collision_scalars[]={
    3.5,0.25,0.5,0,2.5,3.25,-0.25,2.25,-3.25,1.75,-2.75,2,
    2.75,-3.75,3.75,
};
static const uint8_t item_walls_house_5006_collision_boxes[][7]={
    {0,1,2,1,3,4,0},{5,6,1,1,3,4,0},{6,3,5,2,3,4,0},{3,6,0,1,7,4,0},{8,1,1,1,9,4,0},
    {10,1,1,1,11,4,0},{3,1,4,1,7,4,0},{12,1,1,1,11,4,0},{5,1,1,1,9,4,0},{13,1,1,1,7,4,0},
    {14,1,1,1,7,4,0},{13,1,1,1,3,4,0},
};
static const uint8_t item_walls_house_5006_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,
};
static const QlcgBuildingColliderPool item_walls_house_5006_collision={item_walls_house_5006_collision_scalars,item_walls_house_5006_collision_boxes,item_walls_house_5006_collision_indices,0};
static const QlcgBuildingDraw item_extension_11963_d[]={{0,336,0}};
static const QlcgAdaptiveWallRun item_11963_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_TOP},{108,36,QLCG_WALL_TOP},{144,36,QLCG_WALL_FOOT},{180,36,QLCG_WALL_LEFT},{216,36,QLCG_WALL_RIGHT},{252,42,QLCG_WALL_TOP_LEFT},{294,42,QLCG_WALL_TOP_RIGHT}};
#define ITEM_ROW_item_walls_wall_268 {QLCG_BUILDING_ITEM_GENERATED_BASE+514,QLCG_ITEM_WALL,{"item_walls_wall_268","墙板",&item_meshes[514],{7.21,2.58,0.34},{-3.603,0,-0.145},{3.603,2.58,0.198},NULL,0,item_extension_11963_d,1,"house_5006","house_5006_room_1_wayfarer_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_5006_collision,12,0,qlcg_building_material_pool+252809,6,1},5034670,228,336,0,0,0,.wall_runs=item_11963_wall_runs,.wall_run_count=9}
