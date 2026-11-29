/* 自动生成的公共建筑物品 */
static const float item_resting_house_1006_collision_scalars[]={
    0.75,1.25,0.25,0,0.5,-0.25,-0.75,-1.25,-0.5,
};
static const uint8_t item_resting_house_1006_collision_boxes[][7]={
    {0,1,2,2,3,2,0},{0,0,2,2,3,4,0},{0,2,2,2,3,4,0},{0,5,2,2,3,2,0},{0,6,2,2,3,2,0},
    {0,7,2,2,3,2,0},{5,7,0,2,3,2,0},{6,8,2,4,3,2,0},{5,4,0,4,3,4,0},{5,1,0,2,3,2,0},
    {3,6,4,2,3,4,0},{3,5,4,2,3,2,0},
};
static const uint8_t item_resting_house_1006_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,
};
static const QlcgBuildingColliderPool item_resting_house_1006_collision={item_resting_house_1006_collision_scalars,item_resting_house_1006_collision_boxes,item_resting_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1321_s[]={{"socket_seat_ground_01",{0.37,0.35,-0.04},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_1321_d[]={{0,324,0}};
#define ITEM_ROW_item_resting_bed_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+800,QLCG_ITEM_RESTING,{"item_resting_bed_1","木床",&item_meshes[800],{1.37,0.45,2.08},{-0.685,0,-1.04},{0.685,0.453,1.04},item_extension_1321_s,1,item_extension_1321_d,1,"house_1006","house_1006_room_1_wayfarer",QLCG_BUILDING_ITEM,&item_resting_house_1006_collision,12,0,qlcg_building_material_pool+252995,5,1},6253414,216,324,0,0,0}
