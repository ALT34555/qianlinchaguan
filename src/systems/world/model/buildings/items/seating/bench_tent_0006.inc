/* 自动生成的公共建筑物品 */
static const float item_bench_tent_0006_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,
};
static const uint8_t item_bench_tent_0006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,3,2,0,0},{2,2,3,3,1,0,0},
};
static const uint8_t item_bench_tent_0006_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_bench_tent_0006_collision={item_bench_tent_0006_collision_scalars,item_bench_tent_0006_collision_boxes,item_bench_tent_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_14109_s[]={{"socket_seat_chair_01",{0.59,0.513489,0},{0,0,0,1},NULL,0,0.008489}};
static const QlcgBuildingDraw item_extension_14109_d[]={{0,876,2}};
#define ITEM_ROW_item_seating_stool_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+580,QLCG_ITEM_SEAT,{"item_seating_stool_6","歇脚榆木凳",&item_meshes[580],{1.75,0.72,0.39},{-0.875,0,-0.19487},{0.875,0.723197,0.19487},item_extension_14109_s,1,item_extension_14109_d,1,"tent_0006","tent_0006_yard_1_traveller_rest",QLCG_BUILDING_ITEM,&item_bench_tent_0006_collision,4,0,qlcg_building_material_pool+228987,3,1},5478874,326,876,0,0,0,.subtype=QLCG_ITEM_BENCH}
