/* 自动生成的公共建筑物品 */
static const float item_walls_house_5002_collision_scalars[]={
    1.25,0.25,0,1.75,-0.25,0.5,1.5,1.85,
};
static const uint8_t item_walls_house_5002_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,3,7,0},
};
static const uint8_t item_walls_house_5002_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_walls_house_5002_collision={item_walls_house_5002_collision_scalars,item_walls_house_5002_collision_boxes,item_walls_house_5002_collision_indices,0};
static const QlcgBuildingDraw item_extension_9549_d[]={{0,72,0},{72,36,2},{108,36,0}};
static const QlcgAdaptiveWallRun item_9549_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_TOP},{72,36,QLCG_WALL_FOOT},{108,36,QLCG_WALL_FOOT}};
#define ITEM_ROW_item_walls_courtyard_wall_71 {QLCG_BUILDING_ITEM_GENERATED_BASE+557,QLCG_ITEM_WALL,{"item_walls_courtyard_wall_71","院墙",&item_meshes[557],{2.83,1.75,0.43},{-1.414,0,-0.2125},{1.414,1.755,0.2125},NULL,0,item_extension_9549_d,3,"house_5002","house_5002_yard_1_poultry_court_wall",QLCG_BUILDING_ITEM,&item_walls_house_5002_collision,4,0,qlcg_building_material_pool+168381,3,1},5415274,96,144,0,0,0,.wall_runs=item_9549_wall_runs,.wall_run_count=4}
