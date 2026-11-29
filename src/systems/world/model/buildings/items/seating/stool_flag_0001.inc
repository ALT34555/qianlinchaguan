/* 自动生成的公共建筑物品 */
static const float item_stool_flag_0001_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_stool_flag_0001_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{1,3,1,1,0,2,0},{3,3,1,1,0,2,0},
};
static const uint8_t item_stool_flag_0001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_flag_0001_collision={item_stool_flag_0001_collision_scalars,item_stool_flag_0001_collision_boxes,item_stool_flag_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_7_s[]={{"socket_seat_chair_01",{0,0.42,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_7_d[]={{0,192,0}};
#define ITEM_ROW_item_seating_stump_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+358,QLCG_ITEM_SEAT,{"item_seating_stump_2","木桩凳",&item_meshes[358],{0.5,0.42,0.5},{-0.25,0,-0.25},{0.25,0.42,0.25},item_extension_7_s,1,item_extension_7_d,1,"flag_0001","flag_0001_room_1_reed_shelter_stump_seat",QLCG_BUILDING_ITEM,&item_stool_flag_0001_collision,3,0,qlcg_building_material_pool+2719,1,1},4476940,68,192,0,0,0,.subtype=QLCG_ITEM_STOOL}
