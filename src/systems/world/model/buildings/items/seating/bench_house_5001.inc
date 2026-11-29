/* 自动生成的公共建筑物品 */
static const float item_bench_house_5001_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_bench_house_5001_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{0,3,2,1,0,2,0},
};
static const uint8_t item_bench_house_5001_collision_indices[]={
    0,1,
};
static const QlcgBuildingColliderPool item_bench_house_5001_collision={item_bench_house_5001_collision_scalars,item_bench_house_5001_collision_boxes,item_bench_house_5001_collision_indices,0};
static const QlcgBuildingSocket item_extension_9265_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,-0.1}};
static const QlcgBuildingDraw item_extension_9265_d[]={{0,144,0}};
#define ITEM_ROW_item_seating_bench_52 {QLCG_BUILDING_ITEM_GENERATED_BASE+284,QLCG_ITEM_SEAT,{"item_seating_bench_52","长凳",&item_meshes[284],{0.91,0.43,0.38},{-0.455,0,-0.189},{0.455,0.43,0.189},item_extension_9265_s,1,item_extension_9265_d,1,"house_5001","house_5001_yard_1_herb_sorting_sorting_bench",QLCG_BUILDING_ITEM,&item_bench_house_5001_collision,2,0,qlcg_building_material_pool+2,1,1},3416608,96,144,0,0,0,.subtype=QLCG_ITEM_BENCH}
