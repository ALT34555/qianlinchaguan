/* 自动生成的公共建筑物品 */
static const float item_stool_house_4001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_4001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_4001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_4001_collision={item_stool_house_4001_collision_scalars,item_stool_house_4001_collision_boxes,item_stool_house_4001_collision_indices,0};
static const QlcgBuildingSocket item_extension_5864_s[]={{"socket_seat_chair_01",{0,0.4,0},{0,0,0,1},NULL,0,-0.2}};
static const QlcgBuildingDraw item_extension_5864_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_seat_23 {QLCG_BUILDING_ITEM_GENERATED_BASE+222,QLCG_ITEM_SEAT,{"item_seating_seat_23","坐具",&item_meshes[222],{0.67,0.4,0.38},{-0.335,0,-0.19},{0.335,0.4,0.19},item_extension_5864_s,1,item_extension_5864_d,1,"house_4001","house_4001_room_1_accounts_accountkeeper_seat",QLCG_BUILDING_ITEM,&item_stool_house_4001_collision,3,0,qlcg_building_material_pool+20,1,1},2531800,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
