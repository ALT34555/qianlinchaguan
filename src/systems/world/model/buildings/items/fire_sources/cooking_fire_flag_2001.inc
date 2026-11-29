/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_flag_2001_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,1,
};
static const uint8_t item_cooking_fire_flag_2001_collision_boxes[][7]={
    {0,0,1,1,2,3,0},{0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{0,5,1,1,2,3,0},{4,2,0,6,2,3,0},
};
static const uint8_t item_cooking_fire_flag_2001_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_cooking_fire_flag_2001_collision={item_cooking_fire_flag_2001_collision_scalars,item_cooking_fire_flag_2001_collision_boxes,item_cooking_fire_flag_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_164_s[]={{"socket_light_house_1",{0,0.32,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.22,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_164_d[]={{0,180,0}};
#define ITEM_ROW_item_fire_sources_hearth_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+365,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_8","火塘",&item_meshes[365],{1.78,0.57,1.69},{-0.89,0,-0.845},{0.89,0.57,0.845},item_extension_164_s,2,item_extension_164_d,1,"flag_2001","flag_2001_yard_1_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_flag_2001_collision,5,0,qlcg_building_material_pool+118673,3,1},4514308,120,180,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
