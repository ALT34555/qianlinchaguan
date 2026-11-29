/* 自动生成的公共建筑物品 */
static const float item_table_lamp_tent_0002_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_table_lamp_tent_0002_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_table_lamp_tent_0002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_table_lamp_tent_0002_collision={item_table_lamp_tent_0002_collision_scalars,item_table_lamp_tent_0002_collision_boxes,item_table_lamp_tent_0002_collision_indices,0};
static const QlcgBuildingSocket item_extension_13995_s[]={{"socket_light_house_1",{0,0.22,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13995_d[]={{0,264,2}};
#define ITEM_ROW_item_lighting_oil_lamp_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+333,QLCG_ITEM_LIGHT,{"item_lighting_oil_lamp_10","避风油盏",&item_meshes[333],{0.3,0.32,0.3},{-0.15,0,-0.15},{0.15,0.32,0.15},item_extension_13995_s,1,item_extension_13995_d,1,"tent_0002","tent_0002_room_1_antler_hide",QLCG_BUILDING_ITEM,&item_table_lamp_tent_0002_collision,3,0,qlcg_building_material_pool+154388,1,1},4324348,57,264,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
