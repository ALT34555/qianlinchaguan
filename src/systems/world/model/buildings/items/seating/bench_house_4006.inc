/* 自动生成的公共建筑物品 */
static const float item_bench_house_4006_collision_scalars[]={
    0.75,0.25,0.5,-0.25,-0.75,0,
};
static const uint8_t item_bench_house_4006_collision_boxes[][7]={
    {0,1,1,1,1,2,0},{0,3,1,1,1,2,0},{4,5,1,2,1,2,0},{5,5,2,2,5,2,0},{0,1,1,1,5,2,0},
    {0,3,1,1,5,2,0},{3,5,0,2,5,2,0},
};
static const uint8_t item_bench_house_4006_collision_indices[]={
    0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_bench_house_4006_collision={item_bench_house_4006_collision_scalars,item_bench_house_4006_collision_boxes,item_bench_house_4006_collision_indices,0};
static const QlcgBuildingSocket item_extension_8104_s[]={{"socket_seat_chair_01",{0,0.45,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_8104_d[]={{0,36,2},{36,72,0}};
static const QlcgBuildingSocket item_extension_8183_s[]={{"socket_seat_chair_04",{0,0.45,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_8183_d[]={{0,108,2}};
static const QlcgBuildingSocket item_extension_8190_s[]={{"socket_seat_chair_03",{0,0.45,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_75 {QLCG_BUILDING_ITEM_GENERATED_BASE+418,QLCG_ITEM_SEAT,{"item_seating_bench_75","长凳",&item_meshes[418],{1.21,0.45,0.36},{-0.605,0,-0.18},{0.605,0.45,0.18},item_extension_8104_s,1,item_extension_8104_d,2,"house_4006","house_4006_room_1_tea_finish",QLCG_BUILDING_ITEM,&item_bench_house_4006_collision,4,0,qlcg_building_material_pool+253284,2,1},4654828,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_78 {QLCG_BUILDING_ITEM_GENERATED_BASE+419,QLCG_ITEM_SEAT,{"item_seating_bench_78","长凳",&item_meshes[419],{1.35,0.45,0.36},{-0.675,0,-0.18},{0.675,0.45,0.18},item_extension_8183_s,1,item_extension_8183_d,1,"house_4006","house_4006_yard_1_bamboo_sorting",QLCG_BUILDING_ITEM,&item_bench_house_4006_collision,4,0,qlcg_building_material_pool+253284,2,1},4655908,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_79 {QLCG_BUILDING_ITEM_GENERATED_BASE+420,QLCG_ITEM_SEAT,{"item_seating_bench_79","长凳",&item_meshes[420],{1.8,0.45,0.36},{-0.9,0,-0.18},{0.9,0.45,0.18},item_extension_8190_s,1,item_extension_8183_d,1,"house_4006","house_4006_yard_2_spring_paper",QLCG_BUILDING_ITEM,&item_bench_house_4006_collision,3,0,qlcg_building_material_pool+253284,2,5},4656988,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
