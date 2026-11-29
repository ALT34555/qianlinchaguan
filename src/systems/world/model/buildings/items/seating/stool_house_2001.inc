/* 自动生成的公共建筑物品 */
static const float item_stool_house_2001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_2001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_2001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_2001_collision={item_stool_house_2001_collision_scalars,item_stool_house_2001_collision_boxes,item_stool_house_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_2023_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_2023_d[]={{0,216,0}};
#define ITEM_ROW_item_seating_seat_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+105,QLCG_ITEM_SEAT,{"item_seating_seat_11","单人木凳",&item_meshes[105],{0.56,0.43,0.4},{-0.28,0,-0.2},{0.28,0.43,0.2},item_extension_2023_s,1,item_extension_2023_d,1,"house_2001","house_2001_yard_1_potter_wood_seating",QLCG_BUILDING_ITEM,&item_stool_house_2001_collision,3,0,qlcg_building_material_pool+41,1,1},956512,144,216,0,0,0,.subtype=QLCG_ITEM_STOOL}
