/* 自动生成的公共建筑物品 */
static const float item_mat_tent_1003_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_mat_tent_1003_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_mat_tent_1003_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_mat_tent_1003_collision={item_mat_tent_1003_collision_scalars,item_mat_tent_1003_collision_boxes,item_mat_tent_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_14282_s[]={{"socket_seat_ground_01",{0,0.128,-0.12},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_14282_d[]={{0,144,2}};
#define ITEM_ROW_item_seating_mat_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+471,QLCG_ITEM_SEAT,{"item_seating_mat_3","地席",&item_meshes[471],{0.79,0.13,1.01},{-0.395,0,-0.505},{0.395,0.128,0.505},item_extension_14282_s,1,item_extension_14282_d,1,"tent_1003","tent_1003_yard_1_winnowing",QLCG_BUILDING_ITEM,&item_mat_tent_1003_collision,3,0,qlcg_building_material_pool+217165,2,1},4848034,96,144,0,0,0,.subtype=QLCG_ITEM_MAT}
