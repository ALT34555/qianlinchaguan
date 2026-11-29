/* 自动生成的公共建筑物品 */
static const float item_stool_house_4003_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_4003_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_4003_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_4003_collision={item_stool_house_4003_collision_scalars,item_stool_house_4003_collision_boxes,item_stool_house_4003_collision_indices,0};
static const QlcgBuildingSocket item_extension_6664_s[]={{"socket_seat_chair_01",{0,0.47,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_6664_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_seat_24 {QLCG_BUILDING_ITEM_GENERATED_BASE+242,QLCG_ITEM_SEAT,{"item_seating_seat_24","坐具",&item_meshes[242],{0.73,0.47,0.43},{-0.365,0,-0.215},{0.365,0.47,0.215},item_extension_6664_s,1,item_extension_6664_d,1,"house_4003","house_4003_room_1_water_records_roof_clerk_seat",QLCG_BUILDING_ITEM,&item_stool_house_4003_collision,3,0,qlcg_building_material_pool+54,2,1},2918728,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
