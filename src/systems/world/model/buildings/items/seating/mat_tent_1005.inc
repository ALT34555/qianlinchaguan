/* 自动生成的公共建筑物品 */
static const float item_mat_tent_1005_collision_scalars[]={
    0.25,0,0.125,-0.25,0.5,
};
static const uint8_t item_mat_tent_1005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_mat_tent_1005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_mat_tent_1005_collision={item_mat_tent_1005_collision_scalars,item_mat_tent_1005_collision_boxes,item_mat_tent_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_14368_s[]={{"socket_seat_ground_01",{0,0.104,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_14368_d[]={{0,72,2}};
#define ITEM_ROW_item_seating_mat_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+504,QLCG_ITEM_SEAT,{"item_seating_mat_4","地席",&item_meshes[504],{0.77,0.1,0.66},{-0.385,0,-0.33},{0.385,0.104,0.33},item_extension_14368_s,1,item_extension_14368_d,1,"tent_1005","tent_1005_yard_1_mess_socket_seat_ground_01",QLCG_BUILDING_ITEM,&item_mat_tent_1005_collision,3,0,qlcg_building_material_pool+243006,2,1},5020462,48,72,0,0,0,.subtype=QLCG_ITEM_MAT}
