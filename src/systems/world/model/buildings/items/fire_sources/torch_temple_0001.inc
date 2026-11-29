/* 自动生成的公共建筑物品 */
static const float item_torch_temple_0001_collision_scalars[]={
    0.25,0.5,0,0.75,0.35,-0.25,-0.75,1,
};
static const uint8_t item_torch_temple_0001_collision_boxes[][7]={
    {0,1,0,1,2,0,0},{3,0,0,0,0,4,0},{0,5,0,0,2,0,0},{3,5,0,0,0,4,0},{0,6,0,0,2,0,0},
    {5,0,0,3,2,0,0},{5,6,0,0,0,4,0},{6,2,0,1,0,4,0},{6,6,0,0,2,0,0},{2,2,1,7,2,1,0},
    {3,6,0,0,2,0,0},{3,2,0,1,2,1,0},{3,3,0,0,2,0,0},{6,2,0,1,2,1,0},{6,3,0,0,2,0,0},
};
static const uint8_t item_torch_temple_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,
};
static const QlcgBuildingColliderPool item_torch_temple_0001_collision={item_torch_temple_0001_collision_scalars,item_torch_temple_0001_collision_boxes,item_torch_temple_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13701_s[]={{"socket_light_house_1_3",{0,0.256,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.116,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13701_d[]={{0,408,2}};
static const QlcgBuildingSocket item_extension_13716_s[]={{"socket_light_house_1",{0,0.426,0.0084},{0,0,0,1},NULL,0},{"socket_fire",{0,0.286,0.0084},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13716_d[]={{0,540,2}};
#define ITEM_ROW_item_fire_sources_brazier_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+444,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_10","火盆",&item_meshes[444],{1.1,0.2,1.16},{-0.551613,0,-0.58},{0.551613,0.203,0.58},item_extension_13701_s,2,item_extension_13701_d,1,"temple_0001","temple_0001_room_1_cleft",QLCG_BUILDING_ITEM,&item_torch_temple_0001_collision,8,0,qlcg_building_material_pool+253322,2,1},4762744,124,408,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_brazier_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+447,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_13","火盆",&item_meshes[447],{1.76,0.4,1.66},{-0.88,0,-0.8316},{0.88,0.3955,0.8316},item_extension_13716_s,2,item_extension_13716_d,1,"temple_0001","temple_0001_yard_1_fire",QLCG_BUILDING_ITEM,&item_torch_temple_0001_collision,7,0,qlcg_building_material_pool+227536,3,9},4770976,204,540,0,0,0,.subtype=QLCG_ITEM_TORCH}
