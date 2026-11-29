/* 自动生成的公共建筑物品 */
static const float item_stool_house_4005_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_4005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_4005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_4005_collision={item_stool_house_4005_collision_scalars,item_stool_house_4005_collision_boxes,item_stool_house_4005_collision_indices,0};
static const QlcgBuildingSocket item_extension_7649_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_7649_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_92 {QLCG_BUILDING_ITEM_GENERATED_BASE+995,QLCG_ITEM_SEAT,{"item_seating_bench_92","长凳",&item_meshes[992],{0.71,0.43,0.39},{-0.355,0,-0.195},{0.355,0.43,0.195},item_extension_7649_s,1,item_extension_7649_d,1,"house_4005","house_4005_room_1_ceramic_samples_daily_bench",QLCG_BUILDING_ITEM,&item_stool_house_4005_collision,3,0,qlcg_building_material_pool+20,1,1},6835258,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
