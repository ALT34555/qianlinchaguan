/* 自动生成的公共建筑物品 */
static const float item_bench_temple_1002_collision_scalars[]={
    -0.75,0.25,0,0.5,-0.25,0.75,
};
static const uint8_t item_bench_temple_1002_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{2,2,3,3,1,3,0},
    {1,1,5,1,2,3,0},{1,4,5,1,2,3,0},{0,2,1,3,2,3,0},
};
static const uint8_t item_bench_temple_1002_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_bench_temple_1002_collision={item_bench_temple_1002_collision_scalars,item_bench_temple_1002_collision_boxes,item_bench_temple_1002_collision_indices,0};
static const QlcgBuildingSocket item_extension_13888_s[]={{"socket_seat_chair_01",{-0.43,0.47,0.031},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.43,0.47,0.031},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13888_d[]={{0,144,2}};
static const QlcgBuildingSocket item_extension_13889_s[]={{"socket_seat_chair_03",{0,0.47,0.031},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_stone_bench_29 {QLCG_BUILDING_ITEM_GENERATED_BASE+572,QLCG_ITEM_SEAT,{"item_seating_stone_bench_29","青石横座",&item_meshes[572],{1.96,0.47,0.5},{-0.98,0,-0.249},{0.98,0.47,0.249},item_extension_13888_s,2,item_extension_13888_d,1,"temple_1002","temple_1002_yard_1_ember_seats",QLCG_BUILDING_ITEM,&item_bench_temple_1002_collision,5,0,qlcg_building_material_pool+33279,3,1},5465482,96,144,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_30 {QLCG_BUILDING_ITEM_GENERATED_BASE+573,QLCG_ITEM_SEAT,{"item_seating_stone_bench_30","青石横座",&item_meshes[573],{1.42,0.47,0.5},{-0.71,0,-0.249},{0.71,0.47,0.249},item_extension_13889_s,1,item_extension_13888_d,1,"temple_1002","temple_1002_yard_1_ember_seats",QLCG_BUILDING_ITEM,&item_bench_temple_1002_collision,3,0,qlcg_building_material_pool+33279,3,6},5466922,96,144,0,0,0,.subtype=QLCG_ITEM_BENCH}
