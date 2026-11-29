/* 自动生成的公共建筑物品 */
static const float item_mat_house_1006_collision_scalars[]={
    0.25,0,0.125,-0.25,0.5,
};
static const uint8_t item_mat_house_1006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{1,0,4,0,1,2,0},{3,3,0,0,1,2,0},
    {3,0,0,0,1,2,0},
};
static const uint8_t item_mat_house_1006_collision_indices[]={
    0,1,2,3,1,4,0,1,5,4,
};
static const QlcgBuildingColliderPool item_mat_house_1006_collision={item_mat_house_1006_collision_scalars,item_mat_house_1006_collision_boxes,item_mat_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1361_s[]={{"socket_seat_ground_01",{0,0.095,-0.008745},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1361_d[]={{0,162,0}};
static const QlcgBuildingSocket item_extension_1469_s[]={{"socket_seat_ground_01",{0.008745,0.095,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_1470_s[]={{"socket_seat_ground_02",{-0.008745,0.095,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_seat_27 {QLCG_BUILDING_ITEM_GENERATED_BASE+810,QLCG_ITEM_SEAT,{"item_seating_seat_27","蒲草团",&item_meshes[810],{0.57,0.09,0.56},{-0.285594,0,-0.281255},{0.285594,0.095,0.281255},item_extension_1361_s,1,item_extension_1361_d,1,"house_1006","house_1006_room_1_tea_room",QLCG_BUILDING_ITEM,&item_mat_house_1006_collision,3,0,qlcg_building_material_pool+44934,1,1},6269650,29,162,0,0,0,.subtype=QLCG_ITEM_MAT}
#define ITEM_ROW_item_seating_seat_29 {QLCG_BUILDING_ITEM_GENERATED_BASE+828,QLCG_ITEM_SEAT,{"item_seating_seat_29","蒲草团",&item_meshes[828],{0.56,0.09,0.57},{-0.281255,0,-0.285594},{0.281255,0.095,0.285594},item_extension_1469_s,1,item_extension_1361_d,1,"house_1006","house_1006_room_1_go_room",QLCG_BUILDING_ITEM,&item_mat_house_1006_collision,3,0,qlcg_building_material_pool+44934,1,4},6301138,29,162,0,0,0,.subtype=QLCG_ITEM_MAT}
#define ITEM_ROW_item_seating_seat_30 {QLCG_BUILDING_ITEM_GENERATED_BASE+829,QLCG_ITEM_SEAT,{"item_seating_seat_30","蒲草团",&item_meshes[829],{0.56,0.09,0.57},{-0.281255,0,-0.285594},{0.281255,0.095,0.285594},item_extension_1470_s,1,item_extension_1361_d,1,"house_1006","house_1006_room_1_go_room",QLCG_BUILDING_ITEM,&item_mat_house_1006_collision,4,0,qlcg_building_material_pool+44934,1,7},6301810,29,162,0,0,0,.subtype=QLCG_ITEM_MAT}
