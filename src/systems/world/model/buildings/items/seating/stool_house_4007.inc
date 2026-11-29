/* 自动生成的公共建筑物品 */
static const float item_stool_house_4007_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_stool_house_4007_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{0,3,2,1,0,2,0},
};
static const uint8_t item_stool_house_4007_collision_indices[]={
    0,1,
};
static const QlcgBuildingColliderPool item_stool_house_4007_collision={item_stool_house_4007_collision_scalars,item_stool_house_4007_collision_boxes,item_stool_house_4007_collision_indices,0};
static const QlcgBuildingSocket item_extension_8746_s[]={{"socket_seat_chair_02",{0,0.47,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_8746_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_chair_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+275,QLCG_ITEM_SEAT,{"item_seating_chair_1","座椅",&item_meshes[275],{0.74,0.47,0.42},{-0.37,0,-0.21},{0.37,0.47,0.21},item_extension_8746_s,1,item_extension_8746_d,1,"house_4007","house_4007_room_1_tone_registry_register_chair",QLCG_BUILDING_ITEM,&item_stool_house_4007_collision,2,0,qlcg_building_material_pool+1875,2,1},3337456,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
