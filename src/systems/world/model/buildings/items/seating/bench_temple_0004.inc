/* 自动生成的公共建筑物品 */
static const float item_bench_temple_0004_collision_scalars[]={
    0.75,0.25,0,-0.25,0.5,-0.75,
};
static const uint8_t item_bench_temple_0004_collision_boxes[][7]={
    {0,1,1,1,2,1,0},{0,3,1,1,2,1,0},{1,2,1,4,2,1,0},{3,2,1,4,2,1,0},{5,2,1,4,2,1,0},
};
static const uint8_t item_bench_temple_0004_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_bench_temple_0004_collision={item_bench_temple_0004_collision_scalars,item_bench_temple_0004_collision_boxes,item_bench_temple_0004_collision_indices,0};
static const QlcgBuildingSocket item_extension_13803_s[]={{"socket_seat_chair_01",{0,0.31,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13803_d[]={{0,180,2}};
#define ITEM_ROW_item_seating_stone_bench_24 {QLCG_BUILDING_ITEM_GENERATED_BASE+461,QLCG_ITEM_SEAT,{"item_seating_stone_bench_24","石长凳",&item_meshes[461],{1.49,0.31,0.68},{-0.745,0,-0.34},{0.745,0.31,0.34},item_extension_13803_s,1,item_extension_13803_d,1,"temple_0004","temple_0004_yard_1_resonators",QLCG_BUILDING_ITEM,&item_bench_temple_0004_collision,5,0,qlcg_building_material_pool+33373,1,1},4823566,128,180,0,0,0,.subtype=QLCG_ITEM_BENCH}
