/* 自动生成的公共建筑物品 */
static const float item_mat_house_0007_collision_scalars[]={
    0.25,0,0.125,-0.25,0.5,
};
static const uint8_t item_mat_house_0007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_mat_house_0007_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_mat_house_0007_collision={item_mat_house_0007_collision_scalars,item_mat_house_0007_collision_boxes,item_mat_house_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_447_s[]={{"socket_seat_ground_01",{0,0.098874,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_447_d[]={{0,36,0}};
#define ITEM_ROW_item_seating_cushion_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+530,QLCG_ITEM_SEAT,{"item_seating_cushion_1","叠麻坐垫",&item_meshes[530],{0.53,0.1,0.47},{-0.26608,0,-0.235},{0.26608,0.103748,0.235},item_extension_447_s,1,item_extension_447_d,1,"house_0007","house_0007_room_1_string_study",QLCG_BUILDING_ITEM,&item_mat_house_0007_collision,3,0,qlcg_building_material_pool+8780,1,1},5082646,24,36,0,0,0,.subtype=QLCG_ITEM_MAT}
