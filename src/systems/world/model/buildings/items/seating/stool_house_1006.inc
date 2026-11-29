/* 自动生成的公共建筑物品 */
static const float item_stool_house_1006_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_1006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},{1,0,2,0,1,2,0},{1,3,2,0,1,2,0},
};
static const uint8_t item_stool_house_1006_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_stool_house_1006_collision={item_stool_house_1006_collision_scalars,item_stool_house_1006_collision_boxes,item_stool_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1383_s[]={{"socket_seat_chair_01",{0,0.43,-0.008745},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1383_d[]={{0,162,0}};
#define ITEM_ROW_item_seating_seat_28 {QLCG_BUILDING_ITEM_GENERATED_BASE+816,QLCG_ITEM_SEAT,{"item_seating_seat_28","圆榻",&item_meshes[816],{0.57,0.43,0.56},{-0.285594,0,-0.281255},{0.285594,0.43,0.281255},item_extension_1383_s,1,item_extension_1383_d,1,"house_1006","house_1006_room_1_letter_room",QLCG_BUILDING_ITEM,&item_stool_house_1006_collision,3,0,qlcg_building_material_pool+118788,1,1},6276946,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_seat_33 {QLCG_BUILDING_ITEM_GENERATED_BASE+833,QLCG_ITEM_SEAT,{"item_seating_seat_33","圆榻",&item_meshes[816],{0.57,0.43,0.56},{-0.285594,0,-0.281255},{0.285594,0.43,0.281255},item_extension_1383_s,1,item_extension_1383_d,1,"house_1006","house_1006_yard_1_loom_court",QLCG_BUILDING_ITEM,&item_stool_house_1006_collision,2,0,qlcg_building_material_pool+118788,1,4},6276946,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
