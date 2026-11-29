/* 自动生成的公共建筑物品 */
static const float item_bench_house_3002_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,
};
static const uint8_t item_bench_house_3002_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,3,2,3,0},{1,1,1,1,2,3,0},{1,4,1,1,2,3,0},
    {4,2,1,3,2,3,0},
};
static const uint8_t item_bench_house_3002_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_bench_house_3002_collision={item_bench_house_3002_collision_scalars,item_bench_house_3002_collision_boxes,item_bench_house_3002_collision_indices,0};
static const QlcgBuildingSocket item_extension_3946_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_3946_d[]={{0,216,0}};
#define ITEM_ROW_item_seating_bench_23 {QLCG_BUILDING_ITEM_GENERATED_BASE+182,QLCG_ITEM_SEAT,{"item_seating_bench_23","长凳",&item_meshes[182],{1.32,0.43,0.4},{-0.66,0,-0.2},{0.66,0.43,0.2},item_extension_3946_s,1,item_extension_3946_d,1,"house_3002","house_3002_yard_2_boatyard_boat_repair_bench",QLCG_BUILDING_ITEM,&item_bench_house_3002_collision,3,0,qlcg_building_material_pool+41,1,1},2046460,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_40 {QLCG_BUILDING_ITEM_GENERATED_BASE+909,QLCG_ITEM_SEAT,{"item_seating_seat_40","单人木凳",&item_meshes[908],{0.8,0.43,0.4},{-0.4,0,-0.2},{0.4,0.43,0.2},item_extension_3946_s,1,item_extension_3946_d,1,"house_3002","house_3002_room_1_study_wood_seating",QLCG_BUILDING_ITEM,&item_bench_house_3002_collision,3,0,qlcg_building_material_pool+41,1,4},6579106,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
