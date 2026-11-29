/* 自动生成的公共建筑物品 */
static const float item_bench_house_4002_collision_scalars[]={
    0.25,0,0.5,-0.25,0.75,
};
static const uint8_t item_bench_house_4002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},{4,0,0,0,1,2,0},{4,3,0,0,1,2,0},
    {3,1,4,2,1,2,0},
};
static const uint8_t item_bench_house_4002_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_bench_house_4002_collision={item_bench_house_4002_collision_scalars,item_bench_house_4002_collision_boxes,item_bench_house_4002_collision_indices,0};
static const QlcgBuildingSocket item_extension_6141_s[]={{"socket_seat_chair_02",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_6141_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_6193_s[]={{"socket_seat_chair_03",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_6258_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_6258_d[]={{0,108,2}};
#define ITEM_ROW_item_seating_bench_35 {QLCG_BUILDING_ITEM_GENERATED_BASE+226,QLCG_ITEM_SEAT,{"item_seating_bench_35","长凳",&item_meshes[226],{0.93,0.43,0.39},{-0.465,0,-0.195},{0.465,0.43,0.195},item_extension_6141_s,1,item_extension_6141_d,1,"house_4002","house_4002_yard_1_well_daily_bench",QLCG_BUILDING_ITEM,&item_bench_house_4002_collision,3,0,qlcg_building_material_pool+20,1,1},2603164,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_37 {QLCG_BUILDING_ITEM_GENERATED_BASE+234,QLCG_ITEM_SEAT,{"item_seating_bench_37","长凳",&item_meshes[234],{1.32,0.43,0.39},{-0.66,0,-0.195},{0.66,0.43,0.195},item_extension_6193_s,1,item_extension_6141_d,1,"house_4002","house_4002_yard_2_water_garden_daily_bench",QLCG_BUILDING_ITEM,&item_bench_house_4002_collision,3,0,qlcg_building_material_pool+20,1,4},2755096,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_40 {QLCG_BUILDING_ITEM_GENERATED_BASE+236,QLCG_ITEM_SEAT,{"item_seating_bench_40","长凳",&item_meshes[236],{0.83,0.43,0.39},{-0.415,0,-0.195},{0.415,0.43,0.195},item_extension_6258_s,1,item_extension_6258_d,1,"house_4002","house_4002_yard_1_herb_rinse_daily_bench",QLCG_BUILDING_ITEM,&item_bench_house_4002_collision,3,0,qlcg_building_material_pool+20,1,1},2757256,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
