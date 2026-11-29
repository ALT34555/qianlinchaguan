/* 自动生成的公共建筑物品 */
static const float item_bench_house_4001_collision_scalars[]={
    0.75,0.25,0.5,-0.25,-0.75,0,
};
static const uint8_t item_bench_house_4001_collision_boxes[][7]={
    {0,1,1,1,1,2,0},{0,3,1,1,1,2,0},{4,5,1,2,1,2,0},{5,5,2,2,5,2,0},
};
static const uint8_t item_bench_house_4001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_bench_house_4001_collision={item_bench_house_4001_collision_scalars,item_bench_house_4001_collision_boxes,item_bench_house_4001_collision_indices,0};
static const QlcgBuildingSocket item_extension_5797_s[]={{"socket_seat_chair_01",{0,0.4,0},{0,0,0,1},NULL,0,-0.1}};
static const QlcgBuildingDraw item_extension_5797_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_32 {QLCG_BUILDING_ITEM_GENERATED_BASE+221,QLCG_ITEM_SEAT,{"item_seating_bench_32","长凳",&item_meshes[221],{1.15,0.4,0.38},{-0.575,0,-0.19},{0.575,0.4,0.19},item_extension_5797_s,1,item_extension_5797_d,1,"house_4001","house_4001_yard_1_wild_low_rest_bench",QLCG_BUILDING_ITEM,&item_bench_house_4001_collision,4,0,qlcg_building_material_pool+20,1,1},2530720,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
