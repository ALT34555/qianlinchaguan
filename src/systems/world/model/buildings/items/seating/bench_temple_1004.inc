/* 自动生成的公共建筑物品 */
static const float item_bench_temple_1004_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,
};
static const uint8_t item_bench_temple_1004_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,3,2,3,0},
};
static const uint8_t item_bench_temple_1004_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_bench_temple_1004_collision={item_bench_temple_1004_collision_scalars,item_bench_temple_1004_collision_boxes,item_bench_temple_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_13972_s[]={{"socket_seat_chair_01",{-0.43,0.45,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.43,0.45,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13972_d[]={{0,108,2}};
#define ITEM_ROW_item_seating_bench_73 {QLCG_BUILDING_ITEM_GENERATED_BASE+330,QLCG_ITEM_SEAT,{"item_seating_bench_73","候议长凳",&item_meshes[330],{1.76,0.45,0.46},{-0.88,0,-0.23},{0.88,0.45,0.23},item_extension_13972_s,2,item_extension_13972_d,1,"temple_1004","temple_1004_yard_1_relief_table",QLCG_BUILDING_ITEM,&item_bench_temple_1004_collision,3,0,qlcg_building_material_pool+1293,1,1},4313980,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
