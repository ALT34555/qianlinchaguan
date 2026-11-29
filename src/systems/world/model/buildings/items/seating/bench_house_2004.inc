/* 自动生成的公共建筑物品 */
static const float item_bench_house_2004_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,-1.75,1.75,1.5,-1.25,1.25,
};
static const uint8_t item_bench_house_2004_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,3,2,3,0},{2,0,3,0,2,3,0},{2,4,3,0,2,3,0},
    {1,0,0,0,0,3,0},{1,4,0,0,0,3,0},{5,2,0,3,0,3,0},{6,0,0,0,2,3,0},{6,4,0,0,2,3,0},
    {7,0,0,0,2,3,0},{7,4,0,0,2,3,0},{2,2,8,3,0,3,0},{5,0,0,0,2,3,0},{5,4,0,0,2,3,0},
    {9,2,0,3,2,3,0},{10,0,0,0,2,3,0},{10,4,0,0,2,3,0},{1,2,0,3,2,3,0},{2,2,3,3,0,3,0},
};
static const uint8_t item_bench_house_2004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,
};
static const QlcgBuildingColliderPool item_bench_house_2004_collision={item_bench_house_2004_collision_scalars,item_bench_house_2004_collision_boxes,item_bench_house_2004_collision_indices,0};
static const QlcgBuildingSocket item_extension_2433_s[]={{"socket_seat_chair_2",{0,0.59,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_2433_d[]={{0,288,0}};
static const QlcgBuildingSocket item_extension_2466_s[]={{"socket_seat_chair_3",{0,0.53,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_2523_s[]={{"socket_seat_chair_1",{-1.28,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_2",{-0.64,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_3",{0,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_4",{0.64,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_5",{1.28,0.53,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_2523_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_2524_s[]={{"socket_seat_chair_6",{-0.32,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_7",{0.32,0.53,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_2541_s[]={{"socket_seat_chair_1",{-0.64,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_2",{0,0.53,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_3",{0.64,0.53,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_stone_bench_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+124,QLCG_ITEM_SEAT,{"item_seating_stone_bench_1","石长凳",&item_meshes[124],{1.32,0.59,0.58},{-0.66,0,-0.29},{0.66,0.59,0.29},item_extension_2433_s,1,item_extension_2433_d,1,"house_2004","house_2004_room_1_living_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_2004_collision,3,0,qlcg_building_material_pool+252591,7,1},1319764,192,288,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+125,QLCG_ITEM_SEAT,{"item_seating_stone_bench_2","石长凳",&item_meshes[125],{1.15,0.53,0.58},{-0.575,0,-0.29},{0.575,0.53,0.29},item_extension_2466_s,1,item_extension_2433_d,1,"house_2004","house_2004_room_1_terrace_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_2004_collision,5,0,qlcg_building_material_pool+102507,2,4},1322644,192,288,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+127,QLCG_ITEM_SEAT,{"item_seating_stone_bench_3","石长凳",&item_meshes[127],{3.75,0.53,0.58},{-1.875,0,-0.29},{1.875,0.53,0.29},item_extension_2523_s,5,item_extension_2523_d,1,"house_2004","house_2004_room_2_loggia_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_2004_collision,5,0,qlcg_building_material_pool+55,2,9},1330372,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+128,QLCG_ITEM_SEAT,{"item_seating_stone_bench_4","石长凳",&item_meshes[128],{1.4,0.53,0.58},{-0.7,0,-0.29},{0.7,0.53,0.29},item_extension_2524_s,2,item_extension_2523_d,1,"house_2004","house_2004_room_2_loggia_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_2004_collision,3,0,qlcg_building_material_pool+24044,2,1},1331452,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+130,QLCG_ITEM_SEAT,{"item_seating_stone_bench_5","石长凳",&item_meshes[130],{2.3,0.53,0.58},{-1.15,0,-0.29},{1.15,0.53,0.29},item_extension_2541_s,3,item_extension_2523_d,1,"house_2004","house_2004_room_2_belvedere_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_2004_collision,7,0,qlcg_building_material_pool+24044,2,14},1338292,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
