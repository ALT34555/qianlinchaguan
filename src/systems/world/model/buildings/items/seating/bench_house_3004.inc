/* 自动生成的公共建筑物品 */
static const float item_bench_house_3004_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,-1.25,1.25,1,
};
static const uint8_t item_bench_house_3004_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,3,2,3,0},{6,0,0,0,2,3,0},{6,4,0,0,2,3,0},
    {7,0,0,0,2,3,0},{7,4,0,0,2,3,0},{2,2,8,3,0,3,0},
};
static const uint8_t item_bench_house_3004_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_bench_house_3004_collision={item_bench_house_3004_collision_scalars,item_bench_house_3004_collision_boxes,item_bench_house_3004_collision_indices,0};
static const QlcgBuildingSocket item_extension_4445_s[]={{"socket_seat_chair_1",{-0.335,0.515,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_2",{0.335,0.515,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_4445_d[]={{0,144,0}};
static const QlcgBuildingSocket item_extension_4487_s[]={{"socket_seat_chair_1",{-0.67,0.515,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_2",{0,0.515,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_3",{0.67,0.515,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_stone_bench_12 {QLCG_BUILDING_ITEM_GENERATED_BASE+198,QLCG_ITEM_SEAT,{"item_seating_stone_bench_12","石长凳",&item_meshes[198],{1.46,0.52,0.57},{-0.73,0,-0.285},{0.73,0.515,0.285},item_extension_4445_s,2,item_extension_4445_d,1,"house_3004","house_3004_room_3_harbor_tower_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_3004_collision,3,0,qlcg_building_material_pool+48057,3,1},2285608,96,144,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+199,QLCG_ITEM_SEAT,{"item_seating_stone_bench_13","石长凳",&item_meshes[199],{2.75,0.52,0.57},{-1.375,0,-0.285},{1.375,0.515,0.285},item_extension_4487_s,3,item_extension_4445_d,1,"house_3004","house_3004_yard_2_tide_garden_stone_bench",QLCG_BUILDING_ITEM,&item_bench_house_3004_collision,5,0,qlcg_building_material_pool+48057,3,4},2287048,96,144,0,0,0,.subtype=QLCG_ITEM_BENCH}
