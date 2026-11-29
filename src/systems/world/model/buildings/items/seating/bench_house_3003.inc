/* 自动生成的公共建筑物品 */
static const float item_bench_house_3003_collision_scalars[]={
    -1.25,0.25,0,0.5,-0.25,1.25,1,-0.75,0.75,
};
static const uint8_t item_bench_house_3003_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{2,2,6,3,1,3,0},
    {7,1,1,1,2,3,0},{7,4,1,1,2,3,0},{8,1,1,1,2,3,0},{8,4,1,1,2,3,0},{2,2,3,3,1,3,0},
    {1,1,8,1,2,3,0},{1,4,8,1,2,3,0},{7,2,1,3,2,3,0},
};
static const uint8_t item_bench_house_3003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,
};
static const QlcgBuildingColliderPool item_bench_house_3003_collision={item_bench_house_3003_collision_scalars,item_bench_house_3003_collision_boxes,item_bench_house_3003_collision_indices,0};
static const QlcgBuildingSocket item_extension_4216_s[]={{"socket_seat_chair_1",{-1.005,0.48,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_2",{-0.335,0.48,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_3",{0.335,0.48,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_4",{1.005,0.48,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_4216_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_4217_s[]={{"socket_seat_chair_5",{-0.335,0.48,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_6",{0.335,0.48,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_4232_s[]={{"socket_seat_chair_1",{0,0.48,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_stone_bench_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+188,QLCG_ITEM_SEAT,{"item_seating_stone_bench_8","石长凳",&item_meshes[188],{2.95,0.48,0.57},{-1.475,0,-0.285},{1.475,0.48,0.285},item_extension_4216_s,4,item_extension_4216_d,1,"house_3003","house_3003_yard_2_watercourt_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_3003_collision,5,0,qlcg_building_material_pool+55,2,1},2144860,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_9 {QLCG_BUILDING_ITEM_GENERATED_BASE+189,QLCG_ITEM_SEAT,{"item_seating_stone_bench_9","石长凳",&item_meshes[189],{1.74,0.48,0.57},{-0.87,0,-0.285},{0.87,0.48,0.285},item_extension_4217_s,2,item_extension_4216_d,1,"house_3003","house_3003_yard_2_watercourt_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_3003_collision,5,0,qlcg_building_material_pool+55,2,6},2145940,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+191,QLCG_ITEM_SEAT,{"item_seating_stone_bench_11","石长凳",&item_meshes[191],{1.27,0.48,0.57},{-0.635,0,-0.285},{0.635,0.48,0.285},item_extension_4232_s,1,item_extension_4216_d,1,"house_3003","house_3003_yard_2_clayworks_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_3003_collision,3,0,qlcg_building_material_pool+55,2,11},2148892,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
