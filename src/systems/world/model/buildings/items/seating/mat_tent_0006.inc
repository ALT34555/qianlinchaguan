/* 自动生成的公共建筑物品 */
static const float item_mat_tent_0006_collision_scalars[]={
    0.25,0,0.125,-0.25,0.5,
};
static const uint8_t item_mat_tent_0006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_mat_tent_0006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_mat_tent_0006_collision={item_mat_tent_0006_collision_scalars,item_mat_tent_0006_collision_boxes,item_mat_tent_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_14086_s[]={{"socket_seat_ground_01",{0,0.124,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_14086_d[]={{0,288,2}};
static const QlcgBuildingSocket item_extension_14083_s[]={{"socket_seat_ground_01",{0,0.036,-0.14},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_14083_d[]={{0,156,2}};
#define ITEM_ROW_item_seating_woven_cushion_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+469,QLCG_ITEM_SEAT,{"item_seating_woven_cushion_1","草编蒲团",&item_meshes[469],{0.62,0.12,0.62},{-0.31,0,-0.31},{0.31,0.124,0.31},item_extension_14086_s,1,item_extension_14086_d,1,"tent_0006","tent_0006_room_1_vermilion_umbrella",QLCG_BUILDING_ITEM,&item_mat_tent_0006_collision,3,0,qlcg_building_material_pool+66264,1,1},4843294,50,288,0,0,0,.subtype=QLCG_ITEM_MAT}
#define ITEM_ROW_item_seating_mat_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+579,QLCG_ITEM_SEAT,{"item_seating_mat_7","缎带编席",&item_meshes[579],{1.05,0.05,1.65},{-0.525,0,-0.825},{0.525,0.048899,0.825},item_extension_14083_s,1,item_extension_14083_d,1,"tent_0006","tent_0006_room_1_bamboo_wayfarer",QLCG_BUILDING_ITEM,NULL,0,0,qlcg_building_material_pool+5789,1},5477746,68,156,0,0,0,.subtype=QLCG_ITEM_MAT}
