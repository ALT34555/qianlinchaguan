/* 自动生成的公共建筑物品 */
static const float item_bench_house_3001_collision_scalars[]={
    1.25,0.25,0.5,-0.25,-1.25,0,1,
};
static const uint8_t item_bench_house_3001_collision_boxes[][7]={
    {0,1,1,1,1,2,0},{0,3,1,1,1,2,0},{4,5,1,2,1,2,0},{5,5,6,2,5,2,0},
};
static const uint8_t item_bench_house_3001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_bench_house_3001_collision={item_bench_house_3001_collision_scalars,item_bench_house_3001_collision_boxes,item_bench_house_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_3739_s[]={{"socket_seat_chair_01",{-0.47,0.43,0},{0,0,0,1},NULL,0,0},{"socket_seat_chair_02",{0.47,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_3739_d[]={{0,216,0}};
#define ITEM_ROW_item_seating_seat_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+165,QLCG_ITEM_SEAT,{"item_seating_seat_16","双人木长凳",&item_meshes[165],{2.15,0.43,0.4},{-1.075,0,-0.2},{1.075,0.43,0.2},item_extension_3739_s,2,item_extension_3739_d,1,"house_3001","house_3001_yard_2_stable_martial_wood_seating",QLCG_BUILDING_ITEM,&item_bench_house_3001_collision,4,0,qlcg_building_material_pool+41,1,1},1615120,144,216,0,0,0,.subtype=QLCG_ITEM_BENCH}
