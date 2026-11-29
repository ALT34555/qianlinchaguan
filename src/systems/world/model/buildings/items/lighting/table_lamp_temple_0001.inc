/* 自动生成的公共建筑物品 */
static const float item_table_lamp_temple_0001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_table_lamp_temple_0001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_table_lamp_temple_0001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_table_lamp_temple_0001_collision={item_table_lamp_temple_0001_collision_scalars,item_table_lamp_temple_0001_collision_boxes,item_table_lamp_temple_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13707_s[]={{"socket_light_house_1",{0,0.23,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13707_d[]={{0,480,2}};
#define ITEM_ROW_item_lighting_lantern_31 {QLCG_BUILDING_ITEM_GENERATED_BASE+445,QLCG_ITEM_LIGHT,{"item_lighting_lantern_31","灯笼",&item_meshes[445],{0.38,0.52,0.38},{-0.19,0,-0.19},{0.19,0.52,0.19},item_extension_13707_s,1,item_extension_13707_d,1,"temple_0001","temple_0001_room_1_cairn",QLCG_BUILDING_ITEM,&item_table_lamp_temple_0001_collision,3,0,qlcg_building_material_pool+145110,1,1},4765048,145,480,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
