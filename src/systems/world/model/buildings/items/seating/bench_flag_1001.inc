/* 自动生成的公共建筑物品 */
static const float item_bench_flag_1001_collision_scalars[]={
    -0.75,0.25,0,0.5,-0.25,0.75,
};
static const uint8_t item_bench_flag_1001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{1,2,1,3,2,3,0},
    {4,2,1,3,1,3,0},
};
static const uint8_t item_bench_flag_1001_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_bench_flag_1001_collision={item_bench_flag_1001_collision_scalars,item_bench_flag_1001_collision_boxes,item_bench_flag_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_84_s[]={{"socket_seat_chair_01",{0.1,0.523,0},{0,0,0,1},NULL,0,-0.002}};
static const QlcgBuildingDraw item_extension_84_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_74 {QLCG_BUILDING_ITEM_GENERATED_BASE+360,QLCG_ITEM_SEAT,{"item_seating_bench_74","长凳",&item_meshes[360],{1.63,0.52,0.43},{-0.815,0,-0.215},{0.815,0.521,0.215},item_extension_84_s,1,item_extension_84_d,1,"flag_1001","flag_1001_room_1_side_bench",QLCG_BUILDING_ITEM,&item_bench_flag_1001_collision,6,0,qlcg_building_material_pool+20,1,1},4487764,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
