/* 自动生成的公共建筑物品 */
static const float item_table_lamp_temple_0004_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_table_lamp_temple_0004_collision_boxes[][7]={
    {0,1,2,1,0,2,0},{1,3,1,1,0,2,0},{3,3,1,1,0,2,0},
};
static const uint8_t item_table_lamp_temple_0004_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_table_lamp_temple_0004_collision={item_table_lamp_temple_0004_collision_scalars,item_table_lamp_temple_0004_collision_boxes,item_table_lamp_temple_0004_collision_indices,0};
static const QlcgBuildingSocket item_extension_13788_s[]={{"socket_light_house_1",{-0.019201,0.2491,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13788_d[]={{0,414,2}};
#define ITEM_ROW_item_lighting_lamp_43 {QLCG_BUILDING_ITEM_GENERATED_BASE+460,QLCG_ITEM_LIGHT,{"item_lighting_lamp_43","遮片石英灯",&item_meshes[460],{0.52,0.52,0.56},{-0.262467,0,-0.2809},{0.262467,0.5194,0.2809},item_extension_13788_s,1,item_extension_13788_d,1,"temple_0004","temple_0004_room_1_pendant",QLCG_BUILDING_ITEM,&item_table_lamp_temple_0004_collision,3,0,qlcg_building_material_pool+234071,4,1},4821214,127,414,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
