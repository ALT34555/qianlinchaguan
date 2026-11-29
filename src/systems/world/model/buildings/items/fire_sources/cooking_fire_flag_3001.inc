/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_flag_3001_collision_scalars[]={
    1.25,0.75,0.25,0,-0.25,-0.75,-1.25,1,0.5,
};
static const uint8_t item_cooking_fire_flag_3001_collision_boxes[][7]={
    {0,1,2,2,3,2,0},{0,2,2,2,3,2,0},{0,4,2,2,3,2,0},{0,5,2,2,3,2,0},{6,3,2,7,3,2,0},
    {3,3,7,7,3,8,0},
};
static const uint8_t item_cooking_fire_flag_3001_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_cooking_fire_flag_3001_collision={item_cooking_fire_flag_3001_collision_scalars,item_cooking_fire_flag_3001_collision_boxes,item_cooking_fire_flag_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_303_s[]={{"socket_light_house_1",{0,0.32,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.22,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_303_d[]={{0,180,0}};
#define ITEM_ROW_item_fire_sources_stove_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+367,QLCG_ITEM_FIRE,{"item_fire_sources_stove_16","炉灶",&item_meshes[367],{2.25,0.57,1.69},{-1.125,0,-0.845},{1.125,0.57,0.845},item_extension_303_s,2,item_extension_303_d,1,"flag_3001","flag_3001_yard_1_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_flag_3001_collision,6,0,qlcg_building_material_pool+114637,2,1},4516468,120,180,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
