/* 自动生成的公共建筑物品 */
static const float item_pendant_house_4007_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_pendant_house_4007_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_pendant_house_4007_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_house_4007_collision={item_pendant_house_4007_collision_scalars,item_pendant_house_4007_collision_boxes,item_pendant_house_4007_collision_indices,0};
static const QlcgBuildingSocket item_extension_8931_s[]={{"socket_light_house_1_04",{0,-0.0285,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_8931_d[]={{0,72,0}};
#define ITEM_ROW_item_lighting_lamp_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+280,QLCG_ITEM_LIGHT,{"item_lighting_lamp_3","灯具",&item_meshes[280],{0.3,0.36,0.27},{-0.15,0,-0.135},{0.15,0.3565,0.135},item_extension_8931_s,1,item_extension_8931_d,1,"house_4007","house_4007_room_4_observation_tower_hooded_observatory_lamp",QLCG_BUILDING_ITEM,&item_pendant_house_4007_collision,3,0,qlcg_building_material_pool+26973,2,1},3344704,48,72,0,0,0,.subtype=QLCG_ITEM_PENDANT}
