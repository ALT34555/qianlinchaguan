/* 自动生成的公共建筑物品 */
static const float item_bench_house_4004_collision_scalars[]={
    0.75,0.25,0.5,-0.25,0,
};
static const uint8_t item_bench_house_4004_collision_boxes[][7]={
    {0,1,1,1,1,2,0},{0,3,1,1,1,2,0},{4,4,2,2,4,2,0},
};
static const uint8_t item_bench_house_4004_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_bench_house_4004_collision={item_bench_house_4004_collision_scalars,item_bench_house_4004_collision_boxes,item_bench_house_4004_collision_indices,0};
static const QlcgBuildingSocket item_extension_7154_s[]={{"socket_seat_chair_01",{0,0.47,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_7154_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_seat_25 {QLCG_BUILDING_ITEM_GENERATED_BASE+249,QLCG_ITEM_SEAT,{"item_seating_seat_25","坐具",&item_meshes[249],{1,0.47,0.43},{-0.5,0,-0.215},{0.5,0.47,0.215},item_extension_7154_s,1,item_extension_7154_d,1,"house_4004","house_4004_room_1_chartroom_chart_table_seat",QLCG_BUILDING_ITEM,&item_bench_house_4004_collision,3,0,qlcg_building_material_pool+54,2,1},3054808,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
