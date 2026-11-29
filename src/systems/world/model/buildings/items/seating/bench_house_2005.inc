/* 自动生成的公共建筑物品 */
static const float item_bench_house_2005_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,1.25,-0.75,
};
static const uint8_t item_bench_house_2005_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,3,2,3,0},{5,1,1,1,1,3,0},{5,4,1,1,1,3,0},
    {6,2,1,3,2,3,0},{2,2,3,3,1,3,0},{0,2,1,3,2,3,0},
};
static const uint8_t item_bench_house_2005_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_bench_house_2005_collision={item_bench_house_2005_collision_scalars,item_bench_house_2005_collision_boxes,item_bench_house_2005_collision_indices,0};
static const QlcgBuildingSocket item_extension_2771_s[]={{"socket_seat_chair_01",{-0.44,0.44,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.44,0.44,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_2771_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_2777_s[]={{"socket_seat_chair_01",{-0.38,0.44,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.38,0.44,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_2792_s[]={{"socket_seat_chair_01",{-0.57,0.44,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0,0.44,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_03",{0.57,0.44,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+145,QLCG_ITEM_SEAT,{"item_seating_bench_16","长凳",&item_meshes[145],{1.66,0.44,0.42},{-0.83,0,-0.21},{0.83,0.44,0.21},item_extension_2771_s,2,item_extension_2771_d,1,"house_2005","house_2005_yard_1_cistern_bench",QLCG_BUILDING_ITEM,&item_bench_house_2005_collision,3,0,qlcg_building_material_pool+1805,1,1},1476256,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_17 {QLCG_BUILDING_ITEM_GENERATED_BASE+146,QLCG_ITEM_SEAT,{"item_seating_bench_17","长凳",&item_meshes[146],{1.46,0.44,0.42},{-0.73,0,-0.21},{0.73,0.44,0.21},item_extension_2777_s,2,item_extension_2771_d,1,"house_2005","house_2005_yard_1_peony_bench",QLCG_BUILDING_ITEM,&item_bench_house_2005_collision,3,0,qlcg_building_material_pool+1805,1,1},1477336,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_19 {QLCG_BUILDING_ITEM_GENERATED_BASE+147,QLCG_ITEM_SEAT,{"item_seating_bench_19","长凳",&item_meshes[147],{2,0.44,0.42},{-1,0,-0.21},{1,0.44,0.21},item_extension_2792_s,3,item_extension_2771_d,1,"house_2005","house_2005_yard_1_arbor_bench",QLCG_BUILDING_ITEM,&item_bench_house_2005_collision,5,0,qlcg_building_material_pool+1805,1,4},1478416,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
