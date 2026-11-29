/* 自动生成的公共建筑物品 */
static const float item_stool_tent_1003_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_stool_tent_1003_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{0,3,2,1,0,2,0},
};
static const uint8_t item_stool_tent_1003_collision_indices[]={
    0,1,
};
static const QlcgBuildingColliderPool item_stool_tent_1003_collision={item_stool_tent_1003_collision_scalars,item_stool_tent_1003_collision_boxes,item_stool_tent_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_14228_s[]={{"socket_seat_chair_01",{0,0.471081,0},{0,0,0,1},NULL,0,0.023081}};
static const QlcgBuildingDraw item_extension_14228_d[]={{0,456,2}};
static const QlcgBuildingSocket item_extension_14284_s[]={{"socket_seat_chair_03",{0,0.418379,-0.001847},{0,0,0,1},NULL,0,0.028379}};
static const QlcgBuildingDraw item_extension_14284_d[]={{0,252,2}};
#define ITEM_ROW_item_seating_folding_stool_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+341,QLCG_ITEM_SEAT,{"item_seating_folding_stool_1","折凳",&item_meshes[341],{0.72,0.51,0.55},{-0.357713,0,-0.277165},{0.357713,0.514257,0.277165},item_extension_14228_s,1,item_extension_14228_d,1,"tent_1003","tent_1003_room_1_seed_dome_Folding_field_stool",QLCG_BUILDING_ITEM,&item_stool_tent_1003_collision,2,0,qlcg_building_material_pool+113536,2,1},4383028,166,456,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_folding_stool_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+472,QLCG_ITEM_SEAT,{"item_seating_folding_stool_2","折凳",&item_meshes[472],{0.59,0.45,0.52},{-0.295483,0,-0.261852},{0.295483,0.446758,0.261852},item_extension_14284_s,1,item_extension_14284_d,1,"tent_1003","tent_1003_yard_1_winnowing",QLCG_BUILDING_ITEM,&item_stool_tent_1003_collision,2,0,qlcg_building_material_pool+223977,2,1},4849474,94,252,0,0,0,.subtype=QLCG_ITEM_STOOL}
