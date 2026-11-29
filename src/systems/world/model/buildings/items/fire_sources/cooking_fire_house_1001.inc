/* 自动生成的公共建筑物品 */
static const float item_cooking_fire_house_1001_collision_scalars[]={
    0.75,0.25,0,1,-0.25,0.5,
};
static const uint8_t item_cooking_fire_house_1001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},
};
static const uint8_t item_cooking_fire_house_1001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_cooking_fire_house_1001_collision={item_cooking_fire_house_1001_collision_scalars,item_cooking_fire_house_1001_collision_boxes,item_cooking_fire_house_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_519_s[]={{"socket_fire",{0,0.25,0.12},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_519_d[]={{0,348,0}};
#define ITEM_ROW_item_fire_sources_stove_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+38,QLCG_ITEM_FIRE,{"item_fire_sources_stove_1","炉灶",&item_meshes[38],{1.28,0.92,0.96},{-0.64,0,-0.48},{0.64,0.9185,0.48},item_extension_519_s,1,item_extension_519_d,1,"house_1001","house_1001_room_1_kitchen_masonry_hearth",QLCG_BUILDING_ITEM,&item_cooking_fire_house_1001_collision,3,0,qlcg_building_material_pool+252960,5,1},399124,194,348,0,0,0,.subtype=QLCG_ITEM_COOKING_FIRE}
