/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_2001_collision_scalars[]={
    0.75,0.25,0,1,-0.25,0.5,
};
static const uint8_t item_cooking_fire_house_2001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},
};
static const uint8_t item_cooking_fire_house_2001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_2001_collision={item_cooking_fire_house_2001_collision_scalars,item_cooking_fire_house_2001_collision_boxes,item_cooking_fire_house_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_1892_s[]={{"socket_fire",{0,0.25,0.12},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1892_d[]={{0,444,0}};
#define ITEM_ROW_item_fire_sources_hearth_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+99,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_2","火塘",&item_meshes[99],{1.65,0.92,0.96},{-0.825,0,-0.48},{0.825,0.9185,0.48},item_extension_1892_s,1,item_extension_1892_d,1,"house_2001","house_2001_room_1_kitchen_masonry_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_house_2001_collision,3,0,qlcg_building_material_pool+252975,5,1},858340,228,444,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
