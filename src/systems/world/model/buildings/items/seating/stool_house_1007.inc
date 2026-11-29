/* 自动生成的公共建筑物品 */
static const float item_stool_house_1007_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_1007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_1007_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_1007_collision={item_stool_house_1007_collision_scalars,item_stool_house_1007_collision_boxes,item_stool_house_1007_collision_indices,0};
static const QlcgBuildingSocket item_extension_1579_s[]={{"socket_seat_chair_01",{0,0.425,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1579_d[]={{0,72,0}};
#define ITEM_ROW_item_seating_stool_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+540,QLCG_ITEM_SEAT,{"item_seating_stool_3","绒面凳",&item_meshes[540],{0.48,0.43,0.42},{-0.24,0,-0.21},{0.24,0.4255,0.21},item_extension_1579_s,1,item_extension_1579_d,1,"house_1007","house_1007_room_1_string_study",QLCG_BUILDING_ITEM,&item_stool_house_1007_collision,3,0,qlcg_building_material_pool+36172,2,1},5138746,48,72,0,0,0,.subtype=QLCG_ITEM_STOOL}
