/* 自动生成的公共建筑物品 */
static const float item_stool_house_4002_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_house_4002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_stool_house_4002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_stool_house_4002_collision={item_stool_house_4002_collision_scalars,item_stool_house_4002_collision_boxes,item_stool_house_4002_collision_indices,0};
static const QlcgBuildingSocket item_extension_6205_s[]={{"socket_seat_chair_02",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_6205_d[]={{0,108,0}};
#define ITEM_ROW_item_seating_bench_38 {QLCG_BUILDING_ITEM_GENERATED_BASE+235,QLCG_ITEM_SEAT,{"item_seating_bench_38","长凳",&item_meshes[235],{0.64,0.43,0.39},{-0.32,0,-0.195},{0.32,0.43,0.195},item_extension_6205_s,1,item_extension_6205_d,1,"house_4002","house_4002_room_1_water_steward_daily_bench",QLCG_BUILDING_ITEM,&item_stool_house_4002_collision,3,0,qlcg_building_material_pool+20,1,1},2756176,72,108,0,0,0,.subtype=QLCG_ITEM_STOOL}
