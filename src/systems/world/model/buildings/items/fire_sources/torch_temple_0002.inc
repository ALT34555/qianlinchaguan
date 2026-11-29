/* 自动生成的公共建筑物品 */
static const float item_torch_temple_0002_collision_scalars[]={
    0.25,0,0.5,-0.25,0.75,-0.75,
};
static const uint8_t item_torch_temple_0002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},{4,0,0,0,1,4,0},{4,3,0,0,1,4,0},
    {0,1,0,2,1,4,0},{3,4,0,0,1,4,0},{3,0,0,0,1,4,0},{3,3,0,0,1,4,0},{3,5,0,0,1,4,0},
    {0,4,0,0,2,4,0},{0,5,0,0,2,4,0},{5,1,0,2,2,4,0},
};
static const uint8_t item_torch_temple_0002_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,
};
static const QlcgBuildingColliderPool item_torch_temple_0002_collision={item_torch_temple_0002_collision_scalars,item_torch_temple_0002_collision_boxes,item_torch_temple_0002_collision_indices,0};
static const QlcgBuildingSocket item_extension_13732_s[]={{"socket_light_house_1",{0,0.37,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.23,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13732_d[]={{0,1008,2}};
static const QlcgBuildingSocket item_extension_13743_s[]={{"socket_light_house_1",{0,0.75,0},{0,0,0,1},NULL,0},{"socket_fire",{0,0.61,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13743_d[]={{0,1440,2}};
#define ITEM_ROW_item_fire_sources_hearth_9 {QLCG_BUILDING_ITEM_GENERATED_BASE+453,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_9","火塘",&item_meshes[453],{0.84,0.47,0.84},{-0.41855,0,-0.41855},{0.41855,0.470679,0.41855},item_extension_13732_s,2,item_extension_13732_d,1,"temple_0002","temple_0002_room_1_split_sun",QLCG_BUILDING_ITEM,&item_torch_temple_0002_collision,3,0,qlcg_building_material_pool+93640,2,1},4799464,207,1008,0,0,0,.subtype=QLCG_ITEM_TORCH}
#define ITEM_ROW_item_fire_sources_hearth_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+455,QLCG_ITEM_FIRE,{"item_fire_sources_hearth_11","火塘",&item_meshes[455],{1.26,0.85,1.26},{-0.63,0,-0.63},{0.63,0.850679,0.63},item_extension_13743_s,2,item_extension_13743_d,1,"temple_0002","temple_0002_yard_1_embers",QLCG_BUILDING_ITEM,&item_torch_temple_0002_collision,10,0,qlcg_building_material_pool+245568,8,4},4805284,363,1440,0,0,0,.subtype=QLCG_ITEM_TORCH}
