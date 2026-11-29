/* 自动生成的公共建筑物品 */
static const float item_bench_temple_0003_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,
};
static const uint8_t item_bench_temple_0003_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,3,2,3,0},
};
static const uint8_t item_bench_temple_0003_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_bench_temple_0003_collision={item_bench_temple_0003_collision_scalars,item_bench_temple_0003_collision_boxes,item_bench_temple_0003_collision_indices,0};
static const QlcgBuildingSocket item_extension_13763_s[]={{"socket_seat_chair_01",{0,0.45,0.07},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_13763_d[]={{0,108,2}};
#define ITEM_ROW_item_seating_bench_66 {QLCG_BUILDING_ITEM_GENERATED_BASE+320,QLCG_ITEM_SEAT,{"item_seating_bench_66","白石歇脚长凳",&item_meshes[320],{1.73,0.45,0.61},{-0.865,0,-0.305},{0.865,0.45,0.305},item_extension_13763_s,1,item_extension_13763_d,1,"temple_0003","temple_0003_room_1_sundial_roof",QLCG_BUILDING_ITEM,&item_bench_temple_0003_collision,3,0,qlcg_building_material_pool+33279,2,1},4282456,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
