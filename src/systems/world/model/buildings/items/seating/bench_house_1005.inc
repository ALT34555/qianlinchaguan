/* 自动生成的公共建筑物品 */
static const float item_bench_house_1005_collision_scalars[]={
    0.75,0.25,0.5,-0.25,-0.75,0,
};
static const uint8_t item_bench_house_1005_collision_boxes[][7]={
    {0,1,1,1,1,2,0},{0,3,1,1,1,2,0},{4,5,1,2,1,2,0},{5,5,2,2,5,2,0},{0,1,1,1,5,2,0},
    {0,3,1,1,5,2,0},{3,5,0,2,5,2,0},
};
static const uint8_t item_bench_house_1005_collision_indices[]={
    0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_bench_house_1005_collision={item_bench_house_1005_collision_scalars,item_bench_house_1005_collision_boxes,item_bench_house_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_1180_s[]={{"socket_seat_chair_01",{0,0.45,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1180_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_2751_s[]={{"socket_seat_chair_01",{-0.38,0.43,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.38,0.43,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+61,QLCG_ITEM_SEAT,{"item_seating_bench_5","长凳",&item_meshes[61],{1.05,0.45,0.42},{-0.525,0,-0.21},{0.525,0.45,0.21},item_extension_1180_s,1,item_extension_1180_d,1,"house_1005","house_1005_room_1_workshop_bench",QLCG_BUILDING_ITEM,&item_bench_house_1005_collision,4,0,qlcg_building_material_pool+20,1,1},528640,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_14 {QLCG_BUILDING_ITEM_GENERATED_BASE+143,QLCG_ITEM_SEAT,{"item_seating_bench_14","长凳",&item_meshes[143],{1.42,0.43,0.42},{-0.71,0,-0.21},{0.71,0.43,0.21},item_extension_2751_s,2,item_extension_1180_d,1,"house_2005","house_2005_room_2_gallery_bench",QLCG_BUILDING_ITEM,&item_bench_house_1005_collision,3,0,qlcg_building_material_pool+20,1,5},1466896,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
