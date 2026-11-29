/* 自动生成的公共建筑物品 */
static const float item_stool_house_2006_collision_scalars[]={
    0,0.5,0.25,-0.25,
};
static const uint8_t item_stool_house_2006_collision_boxes[][7]={
    {0,0,1,1,0,1,0},{2,2,2,2,0,1,0},{2,3,2,2,0,1,0},{3,2,2,2,0,1,0},{3,3,2,2,0,1,0},
    {0,2,1,2,0,1,0},
};
static const uint8_t item_stool_house_2006_collision_indices[]={
    0,1,2,3,4,5,2,4,
};
static const QlcgBuildingColliderPool item_stool_house_2006_collision={item_stool_house_2006_collision_scalars,item_stool_house_2006_collision_boxes,item_stool_house_2006_collision_indices,0};
static const QlcgBuildingSocket item_extension_3100_s[]={{"socket_seat_chair_01",{0.008745,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_3100_d[]={{0,162,0}};
static const QlcgBuildingSocket item_extension_3101_s[]={{"socket_seat_chair_02",{-0.008745,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_3103_s[]={{"socket_seat_chair_01",{0,0.43,-0.008745},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_seat_35 {QLCG_BUILDING_ITEM_GENERATED_BASE+897,QLCG_ITEM_SEAT,{"item_seating_seat_35","圆榻",&item_meshes[896],{0.56,0.43,0.57},{-0.281255,0,-0.285594},{0.281255,0.43,0.285594},item_extension_3100_s,1,item_extension_3100_d,1,"house_2006","house_2006_yard_1_go_court",QLCG_BUILDING_ITEM,&item_stool_house_2006_collision,1,0,qlcg_building_material_pool+118788,1,1},6549298,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_seat_36 {QLCG_BUILDING_ITEM_GENERATED_BASE+898,QLCG_ITEM_SEAT,{"item_seating_seat_36","圆榻",&item_meshes[897],{0.56,0.43,0.57},{-0.281255,0,-0.285594},{0.281255,0.43,0.285594},item_extension_3101_s,1,item_extension_3100_d,1,"house_2006","house_2006_yard_1_go_court",QLCG_BUILDING_ITEM,&item_stool_house_2006_collision,4,0,qlcg_building_material_pool+118788,1,2},6549970,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_seat_37 {QLCG_BUILDING_ITEM_GENERATED_BASE+900,QLCG_ITEM_SEAT,{"item_seating_seat_37","圆榻",&item_meshes[899],{0.57,0.43,0.56},{-0.285594,0,-0.281255},{0.285594,0.43,0.281255},item_extension_3103_s,1,item_extension_3100_d,1,"house_2006","house_2006_yard_1_hat_court",QLCG_BUILDING_ITEM,&item_stool_house_2006_collision,3,0,qlcg_building_material_pool+118788,1,6},6552802,29,162,0,0,0,.subtype=QLCG_ITEM_STOOL}
