/* 自动生成的公共建筑物品 */
static const float item_bench_house_0006_collision_scalars[]={
    -0.75,0.25,0,0.5,-0.25,0.75,1.25,-1.25,
};
static const uint8_t item_bench_house_0006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{6,1,1,1,1,3,0},
    {6,4,1,1,1,3,0},{7,2,1,3,1,3,0},{2,2,3,3,1,3,0},
};
static const uint8_t item_bench_house_0006_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_bench_house_0006_collision={item_bench_house_0006_collision_scalars,item_bench_house_0006_collision_boxes,item_bench_house_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_430_s[]={{"socket_seat_chair_01",{-0.54,0.482676,0},{0,0,0,1},NULL,0,-0.001324},{"socket_seat_chair_02",{0.52,0.488676,0},{0,0,0,1},NULL,0,-0.001324}};
static const QlcgBuildingDraw item_extension_430_d[]={{0,156,0}};
#define ITEM_ROW_item_seating_seat_26 {QLCG_BUILDING_ITEM_GENERATED_BASE+736,QLCG_ITEM_SEAT,{"item_seating_seat_26","木凳",&item_meshes[736],{2.11,0.49,0.63},{-1.053894,0,-0.313596},{1.053894,0.486242,0.313596},item_extension_430_s,2,item_extension_430_d,1,"house_0006","house_0006_yard_1_rest_court",QLCG_BUILDING_ITEM,&item_bench_house_0006_collision,8,0,qlcg_building_material_pool+5789,1,1},6095758,68,156,0,0,0,.subtype=QLCG_ITEM_BENCH}
