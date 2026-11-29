/* 自动生成的公共建筑物品 */
static const float item_torch_temple_0003_collision_scalars[]={
    0.25,0,0.75,0.5,-0.25,-0.75,1,
};
static const uint8_t item_torch_temple_0003_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,2,0,0,3,2,0},{2,0,0,0,3,2,0},{0,4,0,0,1,2,0},{2,4,0,0,3,2,0},
    {0,5,0,0,3,2,0},{4,1,0,3,1,2,0},{4,5,0,0,3,2,0},{5,1,0,3,3,2,0},{4,2,0,0,3,2,0},
    {0,2,0,0,1,6,0},{3,0,3,0,1,6,0},{3,4,3,0,1,6,0},{2,2,0,0,2,6,0},{0,5,0,0,1,6,0},
    {2,5,0,0,2,6,0},{4,0,0,2,1,6,0},{4,5,0,0,1,6,0},{5,1,0,3,1,6,0},{5,5,0,0,2,6,0},
    {5,2,0,0,2,6,0},
};
static const uint8_t item_torch_temple_0003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,
};
static const QlcgBuildingColliderPool item_torch_temple_0003_collision={item_torch_temple_0003_collision_scalars,item_torch_temple_0003_collision_boxes,item_torch_temple_0003_collision_indices,0};
static const QlcgBuildingSocket item_extension_13761_s[]={{"socket_light_house_2",{0,0.695,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.56,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13761_d[]={{0,648,2}};
static const QlcgBuildingSocket item_extension_13772_s[]={{"socket_light_house_2",{0,0.965,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.83,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_fire_sources_brazier_14 {QLCG_BUILDING_ITEM_GENERATED_BASE+458,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_14","火盆",&item_meshes[458],{1.34,0.72,1.34},{-0.67,0,-0.67},{0.67,0.72,0.67},item_extension_13761_s,2,item_extension_13761_d,1,"temple_0003","temple_0003_room_1_sun_bowl",QLCG_BUILDING_ITEM,&item_torch_temple_0003_collision,10,0,qlcg_building_material_pool+253332,2,1},4815526,129,648,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_brazier_15 {QLCG_BUILDING_ITEM_GENERATED_BASE+459,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_15","火盆",&item_meshes[459],{1.66,0.99,1.66},{-0.83,0,-0.83},{0.83,0.99,0.83},item_extension_13772_s,2,item_extension_13761_d,1,"temple_0003","temple_0003_yard_1_ember_terrace",QLCG_BUILDING_ITEM,&item_torch_temple_0003_collision,11,0,qlcg_building_material_pool+253332,2,11},4818370,129,648,0,0,0,.subtype=QLCG_ITEM_TORCH}
