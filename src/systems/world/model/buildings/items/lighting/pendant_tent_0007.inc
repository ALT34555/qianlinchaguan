/* 自动生成的公共建筑物品 */
static const float item_pendant_tent_0007_collision_scalars[]={
    0.25,0,1,-0.25,0.5,0.75,
};
static const uint8_t item_pendant_tent_0007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{0,0,0,0,1,5,0},{0,3,0,0,1,5,0},
    {3,1,0,4,1,5,0},
};
static const uint8_t item_pendant_tent_0007_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_pendant_tent_0007_collision={item_pendant_tent_0007_collision_scalars,item_pendant_tent_0007_collision_boxes,item_pendant_tent_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_14137_s[]={{"socket_light_house_2",{0,0.34,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14137_d[]={{0,1704,2}};
static const QlcgBuildingSocket item_extension_14138_s[]={{"socket_light_house_1",{0,0.2475,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lantern_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+336,QLCG_ITEM_LIGHT,{"item_lighting_lantern_18","六角行灯",&item_meshes[336],{0.52,0.93,0.6},{-0.259115,0,-0.2992},{0.259115,0.931116,0.2992},item_extension_14137_s,1,item_extension_14137_d,1,"tent_0007","tent_0007_yard_1_lantern_way",QLCG_BUILDING_ITEM,&item_pendant_tent_0007_collision,3,0,qlcg_building_material_pool+221202,4,1},4336948,519,1704,0,0,0,.subtype=QLCG_ITEM_PENDANT}
#define ITEM_ROW_item_lighting_lantern_40 {QLCG_BUILDING_ITEM_GENERATED_BASE+1140,QLCG_ITEM_LIGHT,{"item_lighting_lantern_40","六角行灯",&item_meshes[1137],{0.38,0.68,0.44},{-0.18862,0,-0.2178},{0.18862,0.677798,0.2178},item_extension_14138_s,1,item_extension_14137_d,1,"tent_0007","tent_0007_yard_1_lantern_way",QLCG_BUILDING_ITEM,&item_pendant_tent_0007_collision,3,0,qlcg_building_material_pool+221202,4,4},7805536,519,1704,0,0,0,.subtype=QLCG_ITEM_PENDANT}
