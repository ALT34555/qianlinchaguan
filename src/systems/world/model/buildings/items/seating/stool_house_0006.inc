/* 自动生成的公共建筑物品 */
static const float item_stool_house_0006_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_stool_house_0006_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_stool_house_0006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_0006_collision={item_stool_house_0006_collision_scalars,item_stool_house_0006_collision_boxes,item_stool_house_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_418_s[]={{"socket_seat_chair_01",{0.02,0.279672,-0.01},{0,0,0,1},NULL,0,-0.000328}};
static const QlcgBuildingDraw item_extension_418_d[]={{0,72,0}};
#define ITEM_ROW_item_seating_stump_9 {QLCG_BUILDING_ITEM_GENERATED_BASE+527,QLCG_ITEM_SEAT,{"item_seating_stump_9","粗锯木桩",&item_meshes[527],{0.4,0.3,0.46},{-0.198769,0,-0.229831},{0.198769,0.296779,0.229831},item_extension_418_s,1,item_extension_418_d,1,"house_0006","house_0006_room_1_letter_room",QLCG_BUILDING_ITEM,&item_stool_house_0006_collision,3,0,qlcg_building_material_pool+19,1,1},5075710,26,72,0,0,0,.subtype=QLCG_ITEM_STOOL}
