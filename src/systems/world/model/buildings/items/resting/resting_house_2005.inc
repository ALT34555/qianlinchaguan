/* 自动生成的公共建筑物品 */
static const float item_resting_house_2005_collision_scalars[]={
    0.75,1.25,0.25,0,0.5,-0.25,-0.75,-1.25,
};
static const uint8_t item_resting_house_2005_collision_boxes[][7]={
    {0,1,2,2,3,2,0},{0,0,2,2,3,4,0},{0,2,2,2,3,4,0},{0,5,2,2,3,4,0},{0,6,2,2,3,0,0},
    {5,6,0,2,3,0,0},{6,2,2,0,3,4,0},{5,1,0,2,3,2,0},{3,2,4,0,2,4,0},{0,7,2,2,2,0,0},
    {5,7,0,2,2,0,0},
};
static const uint8_t item_resting_house_2005_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,
};
static const QlcgBuildingColliderPool item_resting_house_2005_collision={item_resting_house_2005_collision_scalars,item_resting_house_2005_collision_boxes,item_resting_house_2005_collision_indices,0};
static const QlcgBuildingDraw item_extension_2711_d[]={{0,180,0}};
#define ITEM_ROW_item_resting_bed_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+880,QLCG_ITEM_RESTING,{"item_resting_bed_3","客床",&item_meshes[879],{1.13,0.77,2},{-0.565,0,-1.00125},{0.565,0.77,1.00125},NULL,0,item_extension_2711_d,1,"house_2005","house_2005_room_1_guest",QLCG_BUILDING_ITEM,&item_resting_house_2005_collision,11,0,qlcg_building_material_pool+253161,3,1},6509530,120,180,0,0,0}
