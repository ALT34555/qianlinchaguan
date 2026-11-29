/* 自动生成的公共建筑物品 */
static const float item_bench_flag_2001_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,
};
static const uint8_t item_bench_flag_2001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,3,2,3,0},
};
static const uint8_t item_bench_flag_2001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_bench_flag_2001_collision={item_bench_flag_2001_collision_scalars,item_bench_flag_2001_collision_boxes,item_bench_flag_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_192_s[]={{"socket_seat_chair_01",{0,0.5,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_192_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+4,QLCG_ITEM_SEAT,{"item_seating_bench_2","长凳",&item_meshes[4],{1.34,0.5,0.36},{-0.67,0,-0.18},{0.67,0.5,0.18},item_extension_192_s,1,item_extension_192_d,1,"flag_2001","flag_2001_yard_1_garden_bench",QLCG_BUILDING_ITEM,&item_bench_flag_2001_collision,3,0,qlcg_building_material_pool+38400,2,1},15988,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
