/* 自动生成的公共建筑物品 */
static const float item_bench_flag_3001_collision_scalars[]={
    0.25,0,1,0.5,-0.25,
};
static const uint8_t item_bench_flag_3001_collision_boxes[][7]={
    {0,1,0,2,1,3,0},{4,1,0,2,1,3,0},
};
static const uint8_t item_bench_flag_3001_collision_indices[]={
    0,1,
};
static const QlcgBuildingColliderPool item_bench_flag_3001_collision={item_bench_flag_3001_collision_scalars,item_bench_flag_3001_collision_boxes,item_bench_flag_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_203_s[]={{"socket_seat_chair_01",{0.03,0.446,0},{0,0.707107,0,0.707107},NULL,0,0}};
static const QlcgBuildingDraw item_extension_203_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_seat_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+6,QLCG_ITEM_SEAT,{"item_seating_seat_1","木长凳",&item_meshes[6],{0.48,0.45,1.38},{-0.24,0,-0.69},{0.24,0.446,0.69},item_extension_203_s,1,item_extension_203_d,1,"flag_3001","flag_3001_room_1_main_civic_fixed_seating",QLCG_BUILDING_ITEM,&item_bench_flag_3001_collision,2,0,qlcg_building_material_pool+20,1,1},96760,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
