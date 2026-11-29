/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_tent_0001_collision_scalars[]={
    0.25,0,2,0.75,-0.25,0.5,-0.75,1.25,1.75,0.125,
};
static const uint8_t item_cooking_fire_tent_0001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{3,0,0,0,1,3,0},{3,4,0,0,1,0,0},{5,3,5,0,1,0,0},{4,3,0,0,1,0,0},
    {4,0,0,0,1,2,0},{6,0,0,0,1,3,0},{6,4,0,0,1,0,0},{1,4,5,0,1,7,0},{1,6,5,0,1,3,0},
    {0,0,0,0,8,2,0},{6,3,0,0,1,9,0},{4,0,0,0,8,2,0},
};
static const uint8_t item_cooking_fire_tent_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,
};
static const QlcgBuildingColliderPool item_cooking_fire_tent_0001_collision={item_cooking_fire_tent_0001_collision_scalars,item_cooking_fire_tent_0001_collision_boxes,item_cooking_fire_tent_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13993_s[]={{"socket_fire",{0.021347,0.321855,0.092543},{0,0,0,1},NULL,0},{"socket_light_house_1",{0.021347,0.381855,0.092543},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13993_d[]={{0,2160,2}};
#define ITEM_ROW_item_fire_sources_hearth_15 {QLCG_BUILDING_ITEM_GENERATED_BASE+497,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_15","火塘",&item_meshes[497],{1.72,1.91,1.78},{-0.861976,0,-0.887922},{0.861976,1.905205,0.887922},item_extension_13993_s,2,item_extension_13993_d,1,"tent_0001","tent_0001_yard_1_stone_hearth_tent_0001_yard_1_stone_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_tent_0001_collision,13,0,qlcg_building_material_pool+253281,3,1},4974118,1045,2160,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
