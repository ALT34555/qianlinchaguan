/* 自动生成的公共建筑物品 */
static const float item_torch_tent_1004_collision_scalars[]={
    0.25,0.5,0,0.75,-0.25,0.85,-0.75,-0.5,
};
static const uint8_t item_torch_tent_1004_collision_boxes[][7]={
    {0,1,0,1,2,3,0},{4,1,0,1,2,3,0},{0,4,0,0,2,3,0},{4,4,0,0,2,3,0},{3,0,0,0,3,5,0},
    {0,6,0,0,3,5,0},{6,4,0,0,3,5,0},{2,3,1,0,2,0,0},{1,0,1,0,2,0,0},{4,0,0,0,2,0,0},
    {3,4,0,0,2,0,0},{0,4,0,0,2,0,0},{0,6,0,0,2,0,0},{4,7,0,1,2,0,0},{6,2,0,1,2,0,0},
};
static const uint8_t item_torch_tent_1004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,
};
static const QlcgBuildingColliderPool item_torch_tent_1004_collision={item_torch_tent_1004_collision_scalars,item_torch_tent_1004_collision_boxes,item_torch_tent_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_14317_s[]={{"socket_fire_left",{0,0.822314,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14317_d[]={{0,612,2}};
static const QlcgBuildingSocket item_extension_14323_s[]={{"socket_fire",{0,0.253344,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14323_d[]={{0,600,2}};
#define ITEM_ROW_item_fire_sources_brazier_20 {QLCG_BUILDING_ITEM_GENERATED_BASE+475,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_20","火盆",&item_meshes[475],{1.14,0.78,1.14},{-0.57,0,-0.57},{0.57,0.782314,0.57},item_extension_14317_s,1,item_extension_14317_d,1,"tent_1004","tent_1004_room_2_khans",QLCG_BUILDING_ITEM,&item_torch_tent_1004_collision,7,0,qlcg_building_material_pool+26346,2,1},4854382,152,612,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_hearth_14 {QLCG_BUILDING_ITEM_GENERATED_BASE+476,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_14","火塘",&item_meshes[476],{1.48,0.25,1.33},{-0.738119,0,-0.666104},{0.738119,0.246689,0.666104},item_extension_14323_s,1,item_extension_14323_d,1,"tent_1004","tent_1004_room_2_shaman",QLCG_BUILDING_ITEM,&item_torch_tent_1004_collision,8,0,qlcg_building_material_pool+32589,1,8},4857430,600,600,0,0,0,.subtype=QLCG_ITEM_TORCH}
