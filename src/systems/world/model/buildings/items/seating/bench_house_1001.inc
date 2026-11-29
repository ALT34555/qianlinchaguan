/* 自动生成的公共建筑物品 */
static const float item_bench_house_1001_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,
};
static const uint8_t item_bench_house_1001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,3,2,3,0},{0,1,1,1,1,3,0},{0,4,1,1,1,3,0},
    {5,2,1,3,1,3,0},{2,2,3,3,2,3,0},
};
static const uint8_t item_bench_house_1001_collision_indices[]={
    0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_bench_house_1001_collision={item_bench_house_1001_collision_scalars,item_bench_house_1001_collision_boxes,item_bench_house_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_638_s[]={{"socket_seat_chair_01",{-0.43,0.43,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.43,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_638_d[]={{0,216,0}};
static const QlcgBuildingSocket item_extension_2018_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_seat_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+40,QLCG_ITEM_SEAT,{"item_seating_seat_5","双人木长凳",&item_meshes[40],{1.62,0.43,0.4},{-0.81,0,-0.2},{0.81,0.43,0.2},item_extension_638_s,2,item_extension_638_d,1,"house_1001","house_1001_yard_1_cookhouse_wood_seating",QLCG_BUILDING_ITEM,&item_bench_house_1001_collision,3,0,qlcg_building_material_pool+41,1,1},404308,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+104,QLCG_ITEM_SEAT,{"item_seating_seat_10","木长凳",&item_meshes[104],{1.12,0.43,0.4},{-0.56,0,-0.2},{0.56,0.43,0.2},item_extension_2018_s,1,item_extension_638_d,1,"house_2001","house_2001_yard_1_washery_wood_seating",QLCG_BUILDING_ITEM,&item_bench_house_1001_collision,4,0,qlcg_building_material_pool+41,1,4},954352,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
