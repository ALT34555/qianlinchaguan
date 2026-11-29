/* 自动生成的公共建筑物品 */
static const float item_bench_house_4003_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,
};
static const uint8_t item_bench_house_4003_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,3,2,3,0},{2,2,3,3,1,3,0},
};
static const uint8_t item_bench_house_4003_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_bench_house_4003_collision={item_bench_house_4003_collision_scalars,item_bench_house_4003_collision_boxes,item_bench_house_4003_collision_indices,0};
static const QlcgBuildingSocket item_extension_6774_s[]={{"socket_seat_chair_01",{0,0.47,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_6774_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_41 {QLCG_BUILDING_ITEM_GENERATED_BASE+243,QLCG_ITEM_SEAT,{"item_seating_bench_41","长凳",&item_meshes[243],{1.64,0.47,0.43},{-0.82,0,-0.215},{0.82,0.47,0.215},item_extension_6774_s,1,item_extension_6774_d,1,"house_4003","house_4003_yard_1_bucket_service_well_bench",QLCG_BUILDING_ITEM,&item_bench_house_4003_collision,4,0,qlcg_building_material_pool+54,2,1},2919808,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
