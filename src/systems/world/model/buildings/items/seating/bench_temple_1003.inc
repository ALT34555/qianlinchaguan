/* 自动生成的公共建筑物品 */
static const float item_bench_temple_1003_collision_scalars[]={
    0,0.25,0.5,-0.25,0.75,-0.75,
};
static const uint8_t item_bench_temple_1003_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{0,3,2,1,0,2,0},{1,1,4,1,0,2,0},{1,3,4,1,0,2,0},{5,0,1,2,0,2,0},
};
static const uint8_t item_bench_temple_1003_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_bench_temple_1003_collision={item_bench_temple_1003_collision_scalars,item_bench_temple_1003_collision_boxes,item_bench_temple_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_13905_s[]={{"socket_seat_chair_01",{0,0.455,0.055},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13905_d[]={{0,108,2}};
#define ITEM_ROW_item_seating_stone_bench_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+324,QLCG_ITEM_SEAT,{"item_seating_stone_bench_16","风磨长石座",&item_meshes[324],{0.93,0.46,0.59},{-0.4628,0,-0.295},{0.4628,0.455,0.295},item_extension_13905_s,1,item_extension_13905_d,1,"temple_1003","temple_1003_room_1_open_rotunda",QLCG_BUILDING_ITEM,&item_bench_temple_1003_collision,2,0,qlcg_building_material_pool+24044,2,1},4290964,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_stone_bench_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+325,QLCG_ITEM_SEAT,{"item_seating_stone_bench_18","风磨长石座",&item_meshes[325],{1.45,0.46,0.59},{-0.725,0,-0.295},{0.725,0.455,0.295},item_extension_13905_s,1,item_extension_13905_d,1,"temple_1003","temple_1003_yard_1_cliff_overlook",QLCG_BUILDING_ITEM,&item_bench_temple_1003_collision,3,0,qlcg_building_material_pool+24044,2,3},4292044,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
