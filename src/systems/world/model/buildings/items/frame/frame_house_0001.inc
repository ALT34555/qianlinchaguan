/* 自动生成的公共建筑物品 */
static const float item_frame_house_0001_collision_scalars[]={
    -1.2,-1.068,0.08,0,2.65,1.068,1.2,1.28,2.49,1.148,
};
static const uint8_t item_frame_house_0001_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{0,5,2,2,3,4,0},{6,1,2,2,3,4,0},{6,5,2,2,3,4,0},{3,1,7,2,8,4,0},
    {0,3,2,9,8,4,0},{3,5,7,2,8,4,0},{6,3,2,9,8,4,0},
};
static const uint8_t item_frame_house_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_frame_house_0001_collision={item_frame_house_0001_collision_scalars,item_frame_house_0001_collision_boxes,item_frame_house_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_14658_s[]={{"socket_roof",{0,2.65,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14658_d[]={{0,288,0}};
#define ITEM_ROW_item_frame_roof_frame_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+719,QLCG_ITEM_FRAME,{"item_frame_roof_frame_1","屋架",&item_meshes[719],{2.56,2.65,2.296},{-1.28,0,-1.148},{1.28,2.65,1.148},item_extension_14658_s,1,item_extension_14658_d,1,"house_2005","house_2005_yard_1_cistern_shelter_roof",QLCG_BUILDING_ITEM,&item_frame_house_0001_collision,8,0,qlcg_building_material_pool+64,1,1},5951116,132,288,3,0,2.67}
