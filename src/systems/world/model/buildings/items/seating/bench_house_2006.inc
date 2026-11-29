/* 自动生成的公共建筑物品 */
static const float item_bench_house_2006_collision_scalars[]={
    0.75,0.25,0,0.5,-0.25,-0.75,1.25,-1.25,1,
};
static const uint8_t item_bench_house_2006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,3,2,3,0},{2,2,3,3,1,3,0},{6,1,1,1,2,3,0},
    {6,4,1,1,2,3,0},{7,2,1,3,2,3,0},{2,2,8,3,1,3,0},
};
static const uint8_t item_bench_house_2006_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_bench_house_2006_collision={item_bench_house_2006_collision_scalars,item_bench_house_2006_collision_boxes,item_bench_house_2006_collision_indices,0};
static const QlcgBuildingSocket item_extension_3074_s[]={{"socket_seat_chair_01",{-0.42,0.45,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.43,0.45,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_3074_d[]={{0,216,0}};
static const QlcgBuildingSocket item_extension_3119_s[]={{"socket_seat_chair_01",{-0.24,0.46,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_3104_s[]={{"socket_seat_chair_01",{-0.63,0.45,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.69,0.45,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_3105_s[]={{"socket_seat_chair_03",{0.23,0.45,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_83 {QLCG_BUILDING_ITEM_GENERATED_BASE+488,QLCG_ITEM_SEAT,{"item_seating_bench_83","临水长坐凳",&item_meshes[488],{1.72,0.45,0.5},{-0.86,0,-0.25},{0.86,0.45,0.25},item_extension_3074_s,2,item_extension_3074_d,1,"house_2006","house_2006_yard_1_spring_court",QLCG_BUILDING_ITEM,&item_bench_house_2006_collision,4,0,qlcg_building_material_pool+63537,2,1},4887250,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_84 {QLCG_BUILDING_ITEM_GENERATED_BASE+489,QLCG_ITEM_SEAT,{"item_seating_bench_84","竹丛中半围坐凳",&item_meshes[489],{1.43,0.46,0.51},{-0.715,0,-0.255},{0.715,0.46,0.255},item_extension_3119_s,1,item_extension_3074_d,1,"house_2006","house_2006_yard_1_bamboo_court",QLCG_BUILDING_ITEM,&item_bench_house_2006_collision,4,0,qlcg_building_material_pool+63537,2,1},4889410,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_38 {QLCG_BUILDING_ITEM_GENERATED_BASE+901,QLCG_ITEM_SEAT,{"item_seating_seat_38","木凳",&item_meshes[900],{2.65,0.45,0.57},{-1.325,0,-0.285},{1.325,0.45,0.285},item_extension_3104_s,2,item_extension_3074_d,1,"house_2006","house_2006_yard_1_rest_court",QLCG_BUILDING_ITEM,&item_bench_house_2006_collision,4,0,qlcg_building_material_pool+63537,2,5},6553474,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_39 {QLCG_BUILDING_ITEM_GENERATED_BASE+902,QLCG_ITEM_SEAT,{"item_seating_seat_39","木凳",&item_meshes[901],{1.49,0.45,0.54},{-0.745,0,-0.27},{0.745,0.45,0.27},item_extension_3105_s,1,item_extension_3074_d,1,"house_2006","house_2006_yard_1_rest_court",QLCG_BUILDING_ITEM,&item_bench_house_2006_collision,4,0,qlcg_building_material_pool+63537,2,1},6555634,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
