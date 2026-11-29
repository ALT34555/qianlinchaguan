/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_2006_collision_scalars[]={
    0.25,0,1.5,-0.25,0.5,
};
static const uint8_t item_floor_lamp_house_2006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_floor_lamp_house_2006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_2006_collision={item_floor_lamp_house_2006_collision_scalars,item_floor_lamp_house_2006_collision_boxes,item_floor_lamp_house_2006_collision_indices,0};
static const QlcgBuildingSocket item_extension_3067_s[]={{"socket_light_house_1",{0,1.41,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3067_d[]={{0,72,0}};
static const QlcgBuildingSocket item_extension_3073_s[]={{"socket_light_house_1",{0,1.53,-0.003268},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3073_d[]={{0,84,0}};
#define ITEM_ROW_item_lighting_lamp_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+389,QLCG_ITEM_LIGHT,{"item_lighting_lamp_11","灯具",&item_meshes[389],{0.11,1.41,0.12},{-0.052828,0,-0.061},{0.052828,1.41,0.061},item_extension_3067_s,1,item_extension_3067_d,1,"house_2006","house_2006_yard_1_sword_court",QLCG_BUILDING_ITEM,&item_floor_lamp_house_2006_collision,3,0,qlcg_building_material_pool+129,1,1},4559500,26,72,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
#define ITEM_ROW_item_lighting_lamp_12 {QLCG_BUILDING_ITEM_GENERATED_BASE+390,QLCG_ITEM_LIGHT,{"item_lighting_lamp_12","灯具",&item_meshes[390],{0.13,1.53,0.13},{-0.064345,0,-0.062732},{0.064345,1.53,0.062732},item_extension_3073_s,1,item_extension_3073_d,1,"house_2006","house_2006_yard_1_spring_court",QLCG_BUILDING_ITEM,&item_floor_lamp_house_2006_collision,3,0,qlcg_building_material_pool+3427,1,1},4559956,30,84,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
