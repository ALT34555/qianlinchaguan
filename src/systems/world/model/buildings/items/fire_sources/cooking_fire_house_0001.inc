/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_0001_collision_scalars[]={
    0.75,-0.25,0.25,1.25,0,1.5,-0.75,1,0.5,-1.25,-0.5,-1.75,
    0.35,-1.5,1.75,
};
static const uint8_t item_cooking_fire_house_0001_collision_boxes[][7]={
    {0,1,2,2,2,3,0},{3,1,2,2,4,5,0},{3,6,2,2,4,5,0},{0,6,2,2,2,3,0},{7,2,8,2,2,8,0},
    {2,8,2,8,2,8,0},{1,8,2,8,2,8,0},{4,1,8,2,2,3,0},{6,1,2,2,4,5,0},{6,2,2,2,2,8,0},
    {6,6,2,2,4,5,0},{9,10,2,8,4,5,0},{10,9,8,2,2,8,0},{4,6,8,2,2,3,0},{2,9,2,2,2,0,0},
    {1,11,2,2,2,8,0},{7,9,8,2,2,8,0},{2,11,2,2,2,12,0},{13,3,8,2,4,0,0},{11,0,2,2,4,0,0},
    {14,14,2,2,4,0,0},{14,3,2,2,4,0,0},{3,3,2,2,4,0,0},
};
static const uint8_t item_cooking_fire_house_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_0001_collision={item_cooking_fire_house_0001_collision_scalars,item_cooking_fire_house_0001_collision_boxes,item_cooking_fire_house_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_362_s[]={{"socket_fire",{0.10026,0.75,-0.483313},{0,0,0,1},NULL,0},{"socket_campfire",{0.10026,0.3,-0.483313},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_362_d[]={{0,1380,0}};
#define ITEM_ROW_item_fire_sources_campfire_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+8,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_1","篝火",&item_meshes[8],{3.98,1.4,3.21},{-1.988621,0,-1.60254},{1.988621,1.4,1.60254},item_extension_362_s,2,item_extension_362_d,1,"house_0001","house_0001_yard_1_campfire",QLCG_BUILDING_ITEM,&item_cooking_fire_house_0001_collision,23,0,qlcg_building_material_pool+253118,4,1},155272,510,1380,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
