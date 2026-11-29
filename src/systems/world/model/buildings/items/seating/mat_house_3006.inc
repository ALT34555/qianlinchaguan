/* 自动生成的公共建筑物品 */
static const float item_mat_house_3006_collision_scalars[]={
    0,0.25,0.5,0.125,-0.25,
};
static const uint8_t item_mat_house_3006_collision_boxes[][7]={
    {0,1,2,1,0,3,0},{1,4,1,1,0,3,0},{4,4,1,1,0,3,0},
};
static const uint8_t item_mat_house_3006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_mat_house_3006_collision={item_mat_house_3006_collision_scalars,item_mat_house_3006_collision_boxes,item_mat_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_5047_s[]={{"socket_seat_ground_01",{0,0.095,-0.008745},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_5047_d[]={{0,162,0}};
#define ITEM_ROW_item_seating_seat_42 {QLCG_BUILDING_ITEM_GENERATED_BASE+933,QLCG_ITEM_SEAT,{"item_seating_seat_42","蒲草团",&item_meshes[931],{0.57,0.09,0.56},{-0.285594,0,-0.281255},{0.285594,0.095,0.281255},item_extension_5047_s,1,item_extension_5047_d,1,"house_3006","house_3006_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_mat_house_3006_collision,3,0,qlcg_building_material_pool+44934,1,1},6667282,29,162,0,0,0,.subtype=QLCG_ITEM_MAT}
