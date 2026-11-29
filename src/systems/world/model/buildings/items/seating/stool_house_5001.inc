/* 自动生成的公共建筑物品 */
static const float item_stool_house_5001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_5001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_5001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_5001_collision={item_stool_house_5001_collision_scalars,item_stool_house_5001_collision_boxes,item_stool_house_5001_collision_indices,0};
static const QlcgBuildingSocket item_extension_9288_s[]={{"socket_seat_chair_01",{0,0.4245,0},{0,0,0,1},NULL,0,-0.2}};
static const QlcgBuildingDraw item_extension_9288_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_stool_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+1001,QLCG_ITEM_SEAT,{"item_seating_stool_8","矮凳",&item_meshes[998],{0.58,0.42,0.39},{-0.29,0,-0.195},{0.29,0.4245,0.195},item_extension_9288_s,1,item_extension_9288_d,1,"house_5001","house_5001_room_1_parlor_board_stool",QLCG_BUILDING_ITEM,&item_stool_house_5001_collision,3,0,qlcg_building_material_pool+20,1,1},6842098,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
