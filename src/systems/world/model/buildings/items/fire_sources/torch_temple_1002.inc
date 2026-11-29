/* 自动生成的公共建筑物品 */
static const float item_torch_temple_1002_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,1,0.6,
};
static const uint8_t item_torch_temple_1002_collision_boxes[][7]={
    {0,1,0,0,2,3,0},{3,0,3,0,2,3,0},{1,4,0,0,2,3,0},{0,4,0,0,2,3,0},{0,5,0,0,2,3,0},
    {4,2,0,6,2,3,0},{5,2,0,3,2,3,0},{1,1,0,0,3,7,0},{1,5,0,0,3,7,0},{5,5,0,0,3,7,0},
    {5,1,0,0,3,7,0},
};
static const uint8_t item_torch_temple_1002_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_torch_temple_1002_collision={item_torch_temple_1002_collision_scalars,item_torch_temple_1002_collision_boxes,item_torch_temple_1002_collision_indices,0};
static const QlcgBuildingSocket item_extension_13884_s[]={{"socket_fire",{0,0.408,0},{0,0,0,1},NULL,0},{"socket_light_house_2",{0,0.56,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13884_d[]={{0,564,2}};
static const QlcgBuildingSocket item_extension_13887_s[]={{"socket_fire",{0,0.408,0},{0,0,0,1},NULL,0},{"socket_light_house_1",{0,0.56,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_fire_sources_brazier_31 {QLCG_BUILDING_ITEM_GENERATED_BASE+569,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_31","反卷盛炭盏",&item_meshes[569],{1.65,0.55,1.74},{-0.827419,0,-0.87},{0.827419,0.55,0.87},item_extension_13884_s,2,item_extension_13884_d,1,"temple_1002","temple_1002_room_1_monsoon_crest",QLCG_BUILDING_ITEM,&item_torch_temple_1002_collision,11,0,qlcg_building_material_pool+213383,1,1},5456638,129,564,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_brazier_32 {QLCG_BUILDING_ITEM_GENERATED_BASE+571,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_32","反卷盛炭盏",&item_meshes[571],{1.56,0.55,1.64},{-0.779866,0,-0.82},{0.779866,0.55,0.82},item_extension_13887_s,2,item_extension_13884_d,1,"temple_1002","temple_1002_yard_1_ember_seats",QLCG_BUILDING_ITEM,&item_torch_temple_1002_collision,7,0,qlcg_building_material_pool+213383,1,12},5462806,129,564,0,0,0,.subtype=QLCG_ITEM_TORCH}
