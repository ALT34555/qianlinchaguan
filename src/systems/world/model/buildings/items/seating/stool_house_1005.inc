/* 自动生成的公共建筑物品 */
static const float item_stool_house_1005_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_stool_house_1005_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_stool_house_1005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_1005_collision={item_stool_house_1005_collision_scalars,item_stool_house_1005_collision_boxes,item_stool_house_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_1275_s[]={{"socket_seat_chair_01",{0,0.22,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1275_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+66,QLCG_ITEM_SEAT,{"item_seating_bench_8","矮木凳",&item_meshes[66],{0.55,0.22,0.42},{-0.275,0,-0.21},{0.275,0.22,0.21},item_extension_1275_s,1,item_extension_1275_d,1,"house_1005","house_1005_yard_1_veggie_trellis_bench",QLCG_BUILDING_ITEM,&item_stool_house_1005_collision,3,0,qlcg_building_material_pool+20,1,1},561352,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
