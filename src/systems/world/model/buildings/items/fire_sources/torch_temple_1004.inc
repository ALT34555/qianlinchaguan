/* 自动生成的公共建筑物品 */
static const float item_torch_temple_1004_collision_scalars[]={
    0.5,0.25,0,0.75,-0.25,0.6,-0.75,
};
static const uint8_t item_torch_temple_1004_collision_boxes[][7]={
    {0,1,0,1,2,0,0},{1,3,1,1,2,0,0},{0,4,0,1,2,0,0},{3,3,1,1,0,5,0},{1,6,1,1,2,0,0},
    {3,6,1,1,0,5,0},{4,1,1,3,2,0,0},{4,6,1,1,2,0,0},{6,2,1,0,2,0,0},{6,6,1,1,0,5,0},
    {6,3,1,1,0,5,0},
};
static const uint8_t item_torch_temple_1004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,
};
static const QlcgBuildingColliderPool item_torch_temple_1004_collision={item_torch_temple_1004_collision_scalars,item_torch_temple_1004_collision_boxes,item_torch_temple_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_13948_s[]={{"socket_fire",{0,0.3792,-0.003202},{0,0,0,1},NULL,0},{"socket_light_house_1_3",{0,0.5214,-0.003202},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13948_d[]={{0,1440,2}};
#define ITEM_ROW_item_fire_sources_brazier_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+327,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_1","铸铁炭盆",&item_meshes[327],{1.61,0.53,1.66},{-0.8058,0,-0.832184},{0.8058,0.533957,0.832184},item_extension_13948_s,2,item_extension_13948_d,1,"temple_1004","temple_1004_room_1_outward_ribs",QLCG_BUILDING_ITEM,&item_torch_temple_1004_collision,11,0,qlcg_building_material_pool+253263,3,1},4297756,340,1440,0,0,0,.subtype=QLCG_ITEM_TORCH}
