/* 自动生成的公共建筑物品 */
static const float item_table_lamp_house_2003_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_table_lamp_house_2003_collision_boxes[][7]={
    {0,1,2,1,0,1,0},{1,3,1,1,0,1,0},{3,3,1,1,0,1,0},
};
static const uint8_t item_table_lamp_house_2003_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_table_lamp_house_2003_collision={item_table_lamp_house_2003_collision_scalars,item_table_lamp_house_2003_collision_boxes,item_table_lamp_house_2003_collision_indices,0};
static const QlcgBuildingSocket item_extension_2314_s[]={{"socket_light_house_1",{0,0.183,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2314_d[]={{0,600,0}};
#define ITEM_ROW_item_lighting_oil_lamp_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+119,QLCG_ITEM_LIGHT,{"item_lighting_oil_lamp_1","油灯",&item_meshes[119],{0.18,0.22,0.18},{-0.09,0,-0.09},{0.09,0.22,0.09},item_extension_2314_s,1,item_extension_2314_d,1,"house_2003","house_2003_room_2_windcatcher_upper_oil_lamp",QLCG_BUILDING_ITEM,&item_table_lamp_house_2003_collision,3,0,qlcg_building_material_pool+253209,3,1},1207624,144,600,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
