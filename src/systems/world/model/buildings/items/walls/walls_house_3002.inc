/* 自动生成的公共建筑物品 */
static const float item_walls_house_3002_collision_scalars[]={
    3.25,0.25,0,2.25,-0.25,0.5,3.5,2.35,2.75,3,2,
};
static const uint8_t item_walls_house_3002_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,3,7,0},{8,1,1,1,2,3,0},
    {8,4,1,1,2,3,0},{4,2,8,5,2,3,0},{2,2,9,5,10,3,0},
};
static const uint8_t item_walls_house_3002_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_walls_house_3002_collision={item_walls_house_3002_collision_scalars,item_walls_house_3002_collision_boxes,item_walls_house_3002_collision_indices,0};
static const QlcgBuildingDraw item_extension_3926_d[]={{0,72,0}};
static const QlcgAdaptiveWallRun item_3926_wall_runs[]={{0,36,QLCG_WALL_SHELL},{36,36,QLCG_WALL_FOOT}};
static const QlcgBuildingDraw item_extension_3932_d[]={{0,36,0}};
static const QlcgAdaptiveWallRun item_3932_wall_runs[]={{0,36,QLCG_WALL_SHELL}};
#define ITEM_ROW_item_walls_wall_38 {QLCG_BUILDING_ITEM_GENERATED_BASE+179,QLCG_ITEM_WALL,{"item_walls_wall_38","墙板",&item_meshes[179],{6.63,2.25,0.26},{-3.315,0,-0.13},{3.315,2.25,0.13},NULL,0,item_extension_3926_d,1,"house_3002","house_3002_room_3_water_tower_wall_east",QLCG_BUILDING_ITEM,&item_walls_house_3002_collision,4,0,qlcg_building_material_pool+36,2,1},1970536,48,72,0,0,0,.wall_runs=item_3926_wall_runs,.wall_run_count=2}
#define ITEM_ROW_item_walls_wall_39 {QLCG_BUILDING_ITEM_GENERATED_BASE+180,QLCG_ITEM_WALL,{"item_walls_wall_39","墙板",&item_meshes[180],{5.96,2.15,0.21},{-2.98,0,-0.105},{2.98,2.15,0.105},NULL,0,item_extension_3932_d,1,"house_3002","house_3002_room_3_water_tower_l2_wall_south",QLCG_BUILDING_ITEM,&item_walls_house_3002_collision,4,0,qlcg_building_material_pool+10,1,5},1971256,24,36,0,0,0,.wall_runs=item_3932_wall_runs,.wall_run_count=1}
