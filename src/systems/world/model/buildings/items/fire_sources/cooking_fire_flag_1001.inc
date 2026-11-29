/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_flag_1001_collision_scalars[]={
    0.5,0.25,0.75,0,-0.25,-0.75,-0.5,
};
static const uint8_t item_cooking_fire_flag_1001_collision_boxes[][7]={
    {0,1,0,2,3,1,0},{4,2,1,1,3,1,0},{4,1,1,1,3,1,0},{5,1,1,1,3,1,0},{6,4,0,1,3,1,0},
    {3,5,0,1,3,1,0},
};
static const uint8_t item_cooking_fire_flag_1001_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_cooking_fire_flag_1001_collision={item_cooking_fire_flag_1001_collision_scalars,item_cooking_fire_flag_1001_collision_boxes,item_cooking_fire_flag_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_99_s[]={{"socket_light_house_1",{-0.036497,0.33013,0.004162},{0,0,0,1},NULL,0},{"socket_fire",{-0.036497,0.23013,0.004162},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_99_d[]={{0,720,0}};
#define ITEM_ROW_item_fire_sources_hearth_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+363,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_7","火塘",&item_meshes[363],{1.46,0.34,1.5},{-0.732249,0,-0.747945},{0.732249,0.34026,0.747945},item_extension_99_s,2,item_extension_99_d,1,"flag_1001","flag_1001_yard_1_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_flag_1001_collision,6,0,qlcg_building_material_pool+253110,3,1},4504060,644,720,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
