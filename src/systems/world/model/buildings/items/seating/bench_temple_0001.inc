/* 自动生成的公共建筑物品 */
static const float item_bench_temple_0001_collision_scalars[]={
    0.25,-0.25,1.25,0,0.5,0.75,-0.75,-1.25,0.35,1,
};
static const uint8_t item_bench_temple_0001_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,0,0,0,3,4,0},{0,0,0,0,3,4,0},{1,0,0,0,3,4,0},{6,0,0,0,3,4,0},
    {7,0,0,0,3,4,0},{2,0,0,0,3,0,0},{7,1,0,0,3,0,0},{5,0,0,0,3,0,0},{0,0,0,0,3,0,0},
    {1,0,0,0,3,0,0},{6,0,0,0,3,0,0},{0,1,5,0,3,0,0},{6,1,0,0,3,0,0},{3,0,4,0,3,0,0},
    {1,5,0,0,3,0,0},{0,6,0,0,3,0,0},{5,0,0,0,0,8,0},{4,0,4,0,3,4,0},{3,1,9,0,3,4,0},
};
static const uint8_t item_bench_temple_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,11,12,15,13,16,17,18,3,4,
    19,
};
static const QlcgBuildingColliderPool item_bench_temple_0001_collision={item_bench_temple_0001_collision_scalars,item_bench_temple_0001_collision_boxes,item_bench_temple_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13725_s[]={{"socket_seat_chair_01",{-0.46853,0.392,0.002477},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.46853,0.392,0.003523},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13725_d[]={{0,132,2}};
static const QlcgBuildingSocket item_extension_13717_s[]={{"socket_seat_chair_01",{-0.023866,0.37,0.007254},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_13718_s[]={{"socket_seat_chair_02",{-0.002125,0.37,-0.024385},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_13721_s[]={{"socket_seat_chair_01",{0,0.392,-0.0034},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_stone_bench_25 {QLCG_BUILDING_ITEM_GENERATED_BASE+493,QLCG_ITEM_SEAT,{"item_seating_stone_bench_25","石长凳",&item_meshes[493],{2.38,0.39,0.59},{-1.19,0,-0.297},{1.19,0.392,0.297},item_extension_13725_s,2,item_extension_13725_d,1,"temple_0001","temple_0001_yard_1_windbreak_socket_seat_chair_01",QLCG_BUILDING_ITEM,&item_bench_temple_0001_collision,8,0,qlcg_building_material_pool+222334,2,1},4962346,80,132,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_26 {QLCG_BUILDING_ITEM_GENERATED_BASE+558,QLCG_ITEM_SEAT,{"item_seating_stone_bench_26","石长凳",&item_meshes[558],{1.37,0.37,0.98},{-0.686865,0,-0.492155},{0.686865,0.37,0.492155},item_extension_13717_s,1,item_extension_13725_d,1,"temple_0001","temple_0001_yard_1_fire_socket_seat_chair_01",QLCG_BUILDING_ITEM,&item_bench_temple_0001_collision,6,0,qlcg_building_material_pool+222334,2,9},5416714,80,132,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_27 {QLCG_BUILDING_ITEM_GENERATED_BASE+559,QLCG_ITEM_SEAT,{"item_seating_stone_bench_27","石长凳",&item_meshes[559],{1.28,0.37,1.06},{-0.641895,0,-0.530001},{0.641895,0.37,0.530001},item_extension_13718_s,1,item_extension_13725_d,1,"temple_0001","temple_0001_yard_1_fire_socket_seat_chair_02",QLCG_BUILDING_ITEM,&item_bench_temple_0001_collision,7,0,qlcg_building_material_pool+222334,2,15},5417938,80,132,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_28 {QLCG_BUILDING_ITEM_GENERATED_BASE+560,QLCG_ITEM_SEAT,{"item_seating_stone_bench_28","石长凳",&item_meshes[560],{1.52,0.39,0.67},{-0.76,0,-0.3366},{0.76,0.392,0.3366},item_extension_13721_s,1,item_extension_13725_d,1,"temple_0001","temple_0001_yard_1_bamboo_socket_seat_chair_01",QLCG_BUILDING_ITEM,&item_bench_temple_0001_collision,4,0,qlcg_building_material_pool+222334,2,22},5419162,80,132,0,0,0,.subtype=QLCG_ITEM_BENCH}
