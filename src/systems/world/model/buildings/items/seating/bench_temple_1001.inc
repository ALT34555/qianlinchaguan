/* 自动生成的公共建筑物品 */
static const float item_bench_temple_1001_collision_scalars[]={
    -1.25,0.25,0,0.5,-0.25,1.25,1.75,-1.75,1,0.75,-0.75,
};
static const uint8_t item_bench_temple_1001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{6,2,1,3,1,3,0},
    {7,2,1,3,1,3,0},{2,2,8,3,1,3,0},{1,1,9,1,2,3,0},{1,4,9,1,2,3,0},{10,2,1,3,2,3,0},
};
static const uint8_t item_bench_temple_1001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_bench_temple_1001_collision={item_bench_temple_1001_collision_scalars,item_bench_temple_1001_collision_boxes,item_bench_temple_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13867_s[]={{"socket_seat_chair_01",{-1.01,0.461,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0,0.461,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_03",{1.01,0.461,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13867_d[]={{0,180,2}};
static const QlcgBuildingSocket item_extension_13868_s[]={{"socket_seat_chair_04",{-0.35,0.461,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_05",{0.35,0.461,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_71 {QLCG_BUILDING_ITEM_GENERATED_BASE+321,QLCG_ITEM_SEAT,{"item_seating_bench_71","廊下长凳",&item_meshes[321],{3.4,0.46,0.44},{-1.7,0,-0.218},{1.7,0.461,0.218},item_extension_13867_s,3,item_extension_13867_d,1,"temple_1001","temple_1001_yard_1_waiting_shelter",QLCG_BUILDING_ITEM,&item_bench_temple_1001_collision,7,0,qlcg_building_material_pool+237732,2,1},4283536,120,180,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_72 {QLCG_BUILDING_ITEM_GENERATED_BASE+322,QLCG_ITEM_SEAT,{"item_seating_bench_72","廊下长凳",&item_meshes[322],{1.36,0.46,0.44},{-0.68,0,-0.218},{0.68,0.461,0.218},item_extension_13868_s,2,item_extension_13867_d,1,"temple_1001","temple_1001_yard_1_waiting_shelter",QLCG_BUILDING_ITEM,&item_bench_temple_1001_collision,3,0,qlcg_building_material_pool+237732,2,8},4285336,120,180,0,0,0,.subtype=QLCG_ITEM_BENCH}
