/* 自动生成的公共建筑物品 */
static const float item_stool_house_3006_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_stool_house_3006_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{1,3,1,1,0,2,0},{3,3,1,1,0,2,0},{1,0,1,2,0,2,0},{3,1,1,1,0,2,0},
};
static const uint8_t item_stool_house_3006_collision_indices[]={
    0,1,2,3,4,2,
};
static const QlcgBuildingColliderPool item_stool_house_3006_collision={item_stool_house_3006_collision_scalars,item_stool_house_3006_collision_boxes,item_stool_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_5035_s[]={{"socket_seat_chair_03",{0.008745,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_5035_d[]={{0,162,0}};
static const QlcgBuildingSocket item_extension_5075_s[]={{"socket_seat_chair_02",{-0.008745,0.43,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_seat_41 {QLCG_BUILDING_ITEM_GENERATED_BASE+932,QLCG_ITEM_SEAT,{"item_seating_seat_41","圆榻",&item_meshes[930],{0.56,0.43,0.57},{-0.281255,0,-0.285594},{0.281255,0.43,0.285594},item_extension_5035_s,1,item_extension_5035_d,1,"house_3006","house_3006_room_3_jade_tower",QLCG_BUILDING_ITEM,&item_stool_house_3006_collision,3,0,qlcg_building_material_pool+118788,1,1},6666610,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_seat_45 {QLCG_BUILDING_ITEM_GENERATED_BASE+936,QLCG_ITEM_SEAT,{"item_seating_seat_45","圆榻",&item_meshes[934],{0.56,0.43,0.57},{-0.281255,0,-0.285594},{0.281255,0.43,0.285594},item_extension_5075_s,1,item_extension_5035_d,1,"house_3006","house_3006_yard_1_go_court",QLCG_BUILDING_ITEM,&item_stool_house_3006_collision,3,0,qlcg_building_material_pool+118788,1,4},6672274,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
