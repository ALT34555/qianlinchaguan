/* 自动生成的公共建筑物品 */
static const float item_mat_tent_0007_collision_scalars[]={
    0.25,0,-0.25,0.125,0.5,
};
static const uint8_t item_mat_tent_0007_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,3,0},{2,1,0,4,1,3,0},
};
static const uint8_t item_mat_tent_0007_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_mat_tent_0007_collision={item_mat_tent_0007_collision_scalars,item_mat_tent_0007_collision_boxes,item_mat_tent_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_14113_s[]={{"socket_seat_ground_01",{0,0.13,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_14113_d[]={{0,216,2}};
#define ITEM_ROW_item_seating_cushion_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+581,QLCG_ITEM_SEAT,{"item_seating_cushion_2","帐内坐垫",&item_meshes[581],{0.94,0.13,0.94},{-0.47,0,-0.47},{0.47,0.13,0.47},item_extension_14113_s,1,item_extension_14113_d,1,"tent_0007","tent_0007_room_1_moonlit_bard",QLCG_BUILDING_ITEM,&item_mat_tent_0007_collision,3,0,qlcg_building_material_pool+193864,1,1},5484538,49,216,0,0,0,.subtype=QLCG_ITEM_MAT}
