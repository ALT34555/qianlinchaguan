/* 自动生成的公共建筑物品 */
static const float item_resting_house_1007_collision_scalars[]={
    0.75,1.25,0.25,0,0.5,-0.25,-0.75,-1.25,1,
};
static const uint8_t item_resting_house_1007_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{0,0,2,2,3,4,0},{0,2,2,2,3,4,0},{0,5,2,2,3,4,0},{0,6,2,2,3,4,0},
    {0,7,2,2,3,4,0},{5,7,0,2,3,4,0},{6,2,2,1,3,4,0},{3,3,4,8,2,4,0},{3,1,4,2,3,4,0},
};
static const uint8_t item_resting_house_1007_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_resting_house_1007_collision={item_resting_house_1007_collision_scalars,item_resting_house_1007_collision_boxes,item_resting_house_1007_collision_indices,0};
static const QlcgBuildingDraw item_extension_1563_d[]={{0,216,0}};
#define ITEM_ROW_item_resting_bed_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+836,QLCG_ITEM_RESTING,{"item_resting_bed_2","卧榻",&item_meshes[835],{1.47,0.55,2.21},{-0.735,0,-1.105},{0.735,0.55,1.105},NULL,0,item_extension_1563_d,1,"house_1007","house_1007_room_1_velvet_rest",QLCG_BUILDING_ITEM,&item_resting_house_1007_collision,10,0,qlcg_building_material_pool+252950,5,1},6313282,144,216,0,0,0}
