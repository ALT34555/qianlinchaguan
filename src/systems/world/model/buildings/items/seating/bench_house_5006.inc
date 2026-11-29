/* 自动生成的公共建筑物品 */
static const float item_bench_house_5006_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,
};
static const uint8_t item_bench_house_5006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,3,2,3,0},{0,1,1,1,1,3,0},{0,4,1,1,1,3,0},
    {5,2,1,3,1,3,0},{2,2,3,3,2,3,0},{1,1,1,1,2,3,0},{4,1,1,1,2,3,0},{1,4,1,1,2,3,0},
    {4,4,1,1,2,3,0},
};
static const uint8_t item_bench_house_5006_collision_indices[]={
    0,1,2,3,4,5,6,5,3,4,7,8,9,10,
};
static const QlcgBuildingColliderPool item_bench_house_5006_collision={item_bench_house_5006_collision_scalars,item_bench_house_5006_collision_boxes,item_bench_house_5006_collision_indices,0};
static const QlcgBuildingSocket item_extension_12446_s[]={{"socket_seat_chair_01",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_12446_d[]={{0,36,2},{36,72,0}};
static const QlcgBuildingSocket item_extension_12481_s[]={{"socket_seat_chair_02",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_12481_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_12483_s[]={{"socket_seat_chair_02",{0,0.43,0},{0,1,0,0},NULL,0,0},{"socket_seat_ground_02",{-0.15,0.095,0.42},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_57 {QLCG_BUILDING_ITEM_GENERATED_BASE+314,QLCG_ITEM_SEAT,{"item_seating_bench_57","长凳",&item_meshes[314],{1.39,0.43,0.38},{-0.695,0,-0.19},{0.695,0.43,0.19},item_extension_12446_s,1,item_extension_12446_d,2,"house_5006","house_5006_room_1_paper_press_workshop_bench",QLCG_BUILDING_ITEM,&item_bench_house_5006_collision,3,0,qlcg_building_material_pool+54,2,1},4275976,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_59 {QLCG_BUILDING_ITEM_GENERATED_BASE+315,QLCG_ITEM_SEAT,{"item_seating_bench_59","长凳",&item_meshes[315],{1.29,0.43,0.38},{-0.645,0,-0.19},{0.645,0.43,0.19},item_extension_12481_s,1,item_extension_12481_d,1,"house_5006","house_5006_room_2_ridge_map_loft_workshop_bench",QLCG_BUILDING_ITEM,&item_bench_house_5006_collision,4,0,qlcg_building_material_pool+54,2,4},4277056,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_81 {QLCG_BUILDING_ITEM_GENERATED_BASE+442,QLCG_ITEM_SEAT,{"item_seating_bench_81","长凳",&item_meshes[442],{1.29,0.43,0.38},{-0.645,0,-0.19},{0.645,0.43,0.19},item_extension_12483_s,2,item_extension_12481_d,1,"house_5006","house_5006_room_2_ridge_map_loft",QLCG_BUILDING_ITEM,&item_bench_house_5006_collision,7,0,qlcg_building_material_pool+54,2,8},4757740,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
