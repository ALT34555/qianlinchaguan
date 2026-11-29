/* 自动生成的公共建筑物品 */
static const float item_bench_tent_0001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_bench_tent_0001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_bench_tent_0001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_bench_tent_0001_collision={item_bench_tent_0001_collision_scalars,item_bench_tent_0001_collision_boxes,item_bench_tent_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13994_s[]={{"socket_seat_chair_01",{0.170862,0.46,-0.056622},{0,0,0,1},NULL,0,0.02}};
static const QlcgBuildingDraw item_extension_13994_d[]={{0,372,2}};
#define ITEM_ROW_item_seating_bench_91 {QLCG_BUILDING_ITEM_GENERATED_BASE+577,QLCG_ITEM_SEAT,{"item_seating_bench_91","织补坐凳",&item_meshes[577],{0.93,0.46,0.6},{-0.46322,0,-0.30138},{0.46322,0.46,0.30138},item_extension_13994_s,1,item_extension_13994_d,1,"tent_0001","tent_0001_yard_1_patch_line",QLCG_BUILDING_ITEM,&item_bench_tent_0001_collision,3,0,qlcg_building_material_pool+68110,1,1},5473474,144,372,0,0,0,.subtype=QLCG_ITEM_BENCH}
