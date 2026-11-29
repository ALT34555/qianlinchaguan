/* 自动生成的公共建筑物品 */
static const float item_table_lamp_house_1007_collision_scalars[]={
    0.25,0,0.75,-0.25,0.5,
};
static const uint8_t item_table_lamp_house_1007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,4,0},{3,3,0,0,1,0,0},{3,0,0,0,1,4,0},
};
static const uint8_t item_table_lamp_house_1007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_table_lamp_house_1007_collision={item_table_lamp_house_1007_collision_scalars,item_table_lamp_house_1007_collision_boxes,item_table_lamp_house_1007_collision_indices,0};
static const QlcgBuildingSocket item_extension_1566_s[]={{"socket_light_house_1",{0,0.47,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1566_d[]={{0,312,0}};
static const QlcgBuildingSocket item_extension_1837_s[]={{"socket_light_house_1",{0,0.43,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_crystal_lamp_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+83,QLCG_ITEM_LIGHT,{"item_lighting_crystal_lamp_4","切晶灯座",&item_meshes[83],{0.38,0.67,0.38},{-0.19,0,-0.19},{0.19,0.67,0.19},item_extension_1566_s,1,item_extension_1566_d,1,"house_1007","house_1007_room_1_string_study",QLCG_BUILDING_ITEM,&item_table_lamp_house_1007_collision,4,0,qlcg_building_material_pool+71967,3,1},718960,126,312,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
#define ITEM_ROW_item_lighting_crystal_lamp_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+87,QLCG_ITEM_LIGHT,{"item_lighting_crystal_lamp_10","切晶灯座",&item_meshes[87],{0.38,0.63,0.38},{-0.19,0,-0.19},{0.19,0.63,0.19},item_extension_1837_s,1,item_extension_1566_d,1,"house_1007","house_1007_yard_1_folio_desk",QLCG_BUILDING_ITEM,&item_table_lamp_house_1007_collision,4,0,qlcg_building_material_pool+71967,3,1},726532,126,312,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
