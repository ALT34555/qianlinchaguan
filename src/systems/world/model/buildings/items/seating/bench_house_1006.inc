/* 自动生成的公共建筑物品 */
static const float item_bench_house_1006_collision_scalars[]={
    0.25,0,0.5,-0.25,1.25,-1,0.75,-0.75,
};
static const uint8_t item_bench_house_1006_collision_boxes[][7]={
    {0,1,0,2,1,2,0},{3,1,0,2,1,2,0},{4,0,0,0,1,2,0},{4,3,0,0,1,2,0},{5,1,2,2,1,2,0},
    {1,1,2,2,0,2,0},{6,1,0,2,1,2,0},{6,0,0,0,1,2,0},{6,3,0,0,1,2,0},{7,1,0,2,1,2,0},
};
static const uint8_t item_bench_house_1006_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,5,
};
static const QlcgBuildingColliderPool item_bench_house_1006_collision={item_bench_house_1006_collision_scalars,item_bench_house_1006_collision_boxes,item_bench_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1483_s[]={{"socket_seat_chair_01",{0,0.46,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1483_d[]={{0,216,0}};
static const QlcgBuildingSocket item_extension_1508_s[]={{"socket_seat_chair_01",{-0.73,0.44,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.75,0.44,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_1521_s[]={{"socket_seat_chair_01",{0.36,0.46,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_seat_31 {QLCG_BUILDING_ITEM_GENERATED_BASE+830,QLCG_ITEM_SEAT,{"item_seating_seat_31","木凳",&item_meshes[830],{0.44,0.46,0.95},{-0.22,0,-0.475},{0.22,0.46,0.475},item_extension_1483_s,1,item_extension_1483_d,1,"house_1006","house_1006_yard_1_spring_court",QLCG_BUILDING_ITEM,&item_bench_house_1006_collision,2,0,qlcg_building_material_pool+63537,2,1},6302482,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_32 {QLCG_BUILDING_ITEM_GENERATED_BASE+832,QLCG_ITEM_SEAT,{"item_seating_seat_32","木凳",&item_meshes[832],{2.31,0.44,0.53},{-1.155,0,-0.265},{1.155,0.44,0.265},item_extension_1508_s,2,item_extension_1483_d,1,"house_1006","house_1006_yard_1_rest_court",QLCG_BUILDING_ITEM,&item_bench_house_1006_collision,5,0,qlcg_building_material_pool+63537,2,3},6306802,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_34 {QLCG_BUILDING_ITEM_GENERATED_BASE+835,QLCG_ITEM_SEAT,{"item_seating_seat_34","木凳",&item_meshes[834],{1.58,0.46,0.53},{-0.79,0,-0.265},{0.79,0.46,0.265},item_extension_1521_s,1,item_extension_1483_d,1,"house_1006","house_1006_yard_1_bamboo_court",QLCG_BUILDING_ITEM,&item_bench_house_1006_collision,4,0,qlcg_building_material_pool+63537,2,8},6311122,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
