/* 自动生成的公共建筑物品 */
static const float item_torch_temple_1003_collision_scalars[]={
    0,0.25,0.5,0.75,-0.25,0.85,-0.75,
};
static const uint8_t item_torch_temple_1003_collision_boxes[][7]={
    {0,1,2,1,0,3,0},{1,4,1,1,0,3,0},{4,4,1,1,0,3,0},{1,1,1,1,0,3,0},{4,0,1,2,0,3,0},
    {1,3,1,1,2,3,0},{3,1,1,1,3,5,0},{3,4,1,1,2,3,0},{1,6,1,1,2,3,0},{4,6,1,1,2,3,0},
    {6,0,1,2,2,3,0},{4,3,1,1,2,3,0},{2,1,2,1,0,3,0},{1,3,1,1,0,3,0},{1,6,1,1,0,3,0},
    {4,1,1,3,0,3,0},{6,4,1,1,0,3,0},{6,1,1,1,2,3,0},
};
static const uint8_t item_torch_temple_1003_collision_indices[]={
    0,1,2,3,1,4,5,6,7,8,9,10,11,12,13,1,14,15,16,7,9,17,
};
static const QlcgBuildingColliderPool item_torch_temple_1003_collision={item_torch_temple_1003_collision_scalars,item_torch_temple_1003_collision_boxes,item_torch_temple_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_13903_s[]={{"socket_light_house_2",{0,0.722,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.587,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13903_d[]={{0,708,2}};
static const QlcgBuildingSocket item_extension_13908_s[]={{"socket_light_house_2",{0,0.822,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.687,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingSocket item_extension_13929_s[]={{"socket_light_house_2",{0,0.832,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.697,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_fire_sources_brazier_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+466,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_16","火盆",&item_meshes[466],{0.92,0.7,0.92},{-0.46,0,-0.46},{0.46,0.705,0.46},item_extension_13903_s,2,item_extension_13903_d,1,"temple_1003","temple_1003_room_1_three_summit_arches",QLCG_BUILDING_ITEM,&item_torch_temple_1003_collision,3,0,qlcg_building_material_pool+253191,3,1},4832566,180,708,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_brazier_17 {QLCG_BUILDING_ITEM_GENERATED_BASE+467,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_17","火盆",&item_meshes[467],{1.3,0.81,1.3},{-0.65,0,-0.65},{0.65,0.805,0.65},item_extension_13908_s,2,item_extension_13903_d,1,"temple_1003","temple_1003_room_1_open_rotunda",QLCG_BUILDING_ITEM,&item_torch_temple_1003_collision,10,0,qlcg_building_material_pool+253191,3,4},4836142,180,708,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_brazier_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+468,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_18","火盆",&item_meshes[468],{1.44,0.81,1.44},{-0.72,0,-0.72},{0.72,0.815,0.72},item_extension_13929_s,2,item_extension_13903_d,1,"temple_1003","temple_1003_yard_1_windward_hearth",QLCG_BUILDING_ITEM,&item_torch_temple_1003_collision,9,0,qlcg_building_material_pool+253191,3,14},4839718,180,708,0,0,0,.subtype=QLCG_ITEM_TORCH}
