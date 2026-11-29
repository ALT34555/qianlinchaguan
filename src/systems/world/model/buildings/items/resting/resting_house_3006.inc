/* 自动生成的公共建筑物品 */
static const float item_resting_house_3006_collision_scalars[]={
    0.75,1.25,0.25,0.5,0,-0.25,-0.75,-1.25,
};
static const uint8_t item_resting_house_3006_collision_boxes[][7]={
    {0,1,2,2,2,3,0},{0,0,2,2,4,3,0},{0,2,2,2,2,3,0},{0,5,2,2,2,3,0},{0,6,2,2,4,3,0},
    {0,7,2,2,2,3,0},{5,7,0,2,2,3,0},{6,6,2,2,4,3,0},{5,4,0,3,2,3,0},{5,0,0,2,4,3,0},
    {5,1,0,2,2,3,0},{4,6,3,2,2,3,0},
};
static const uint8_t item_resting_house_3006_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,
};
static const QlcgBuildingColliderPool item_resting_house_3006_collision={item_resting_house_3006_collision_scalars,item_resting_house_3006_collision_boxes,item_resting_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_4794_s[]={{"socket_seat_ground_01",{0.37,0.43,-0.04},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_4794_d[]={{0,324,0}};
#define ITEM_ROW_item_resting_bed_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+930,QLCG_ITEM_RESTING,{"item_resting_bed_5","木床",&item_meshes[928],{1.37,0.53,2.08},{-0.685,0,-1.04},{0.685,0.533,1.04},item_extension_4794_s,1,item_extension_4794_d,1,"house_3006","house_3006_room_1_wayfarer",QLCG_BUILDING_ITEM,&item_resting_house_3006_collision,12,0,qlcg_building_material_pool+252995,5,1},6661738,216,324,0,0,0}
