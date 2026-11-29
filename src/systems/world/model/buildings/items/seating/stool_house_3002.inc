/* 自动生成的公共建筑物品 */
static const float item_stool_house_3002_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_3002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_3002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_3002_collision={item_stool_house_3002_collision_scalars,item_stool_house_3002_collision_boxes,item_stool_house_3002_collision_indices,0};
static const QlcgBuildingSocket item_extension_3948_s[]={{"socket_seat_chair_02",{0,0.41,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_3948_d[]={{0,192,0}};
#define ITEM_ROW_item_seating_stone_stool_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+183,QLCG_ITEM_SEAT,{"item_seating_stone_stool_1","石凳",&item_meshes[183],{0.49,0.41,0.49},{-0.245,0,-0.245},{0.245,0.41,0.245},item_extension_3948_s,1,item_extension_3948_d,1,"house_3002","house_3002_yard_2_boatyard_stone_stool",QLCG_BUILDING_ITEM,&item_stool_house_3002_collision,3,0,qlcg_building_material_pool+43998,1,1},2048620,68,192,0,0,0,.subtype=QLCG_ITEM_STOOL}
