/* 自动生成的公共建筑物品 */
static const float item_stool_house_2005_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_2005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_2005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_2005_collision={item_stool_house_2005_collision_scalars,item_stool_house_2005_collision_boxes,item_stool_house_2005_collision_indices,0};
static const QlcgBuildingSocket item_extension_2720_s[]={{"socket_seat_chair_01",{0,0.44,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_2720_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_12 {QLCG_BUILDING_ITEM_GENERATED_BASE+142,QLCG_ITEM_SEAT,{"item_seating_bench_12","长凳",&item_meshes[142],{0.65,0.44,0.42},{-0.325,0,-0.21},{0.325,0.44,0.21},item_extension_2720_s,1,item_extension_2720_d,1,"house_2005","house_2005_room_2_reading_bench",QLCG_BUILDING_ITEM,&item_stool_house_2005_collision,3,0,qlcg_building_material_pool+20,1,1},1465816,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
