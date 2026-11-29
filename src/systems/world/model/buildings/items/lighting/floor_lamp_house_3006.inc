/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_3006_collision_scalars[]={
    -0.25,0.25,0,2,0.5,1.75,
};
static const uint8_t item_floor_lamp_house_3006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,0,1,1,2,3,0},{2,1,4,1,5,3,0},{2,0,4,1,5,3,0},
};
static const uint8_t item_floor_lamp_house_3006_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_3006_collision={item_floor_lamp_house_3006_collision_scalars,item_floor_lamp_house_3006_collision_boxes,item_floor_lamp_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_5050_s[]={{"socket_light_house_1",{0.160981,1.76,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_5050_d[]={{0,132,0}};
static const QlcgBuildingSocket item_extension_5111_s[]={{"socket_light_house_2_2",{0.160981,1.79,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lamp_20 {QLCG_BUILDING_ITEM_GENERATED_BASE+401,QLCG_ITEM_LIGHT,{"item_lighting_lamp_20","灯具",&item_meshes[401],{0.34,1.99,0.12},{-0.170981,0,-0.06},{0.170981,1.99,0.06},item_extension_5050_s,1,item_extension_5050_d,1,"house_3006","house_3006_yard_1_sword_court",QLCG_BUILDING_ITEM,&item_floor_lamp_house_3006_collision,4,0,qlcg_building_material_pool+136068,2,1},4579708,48,132,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
#define ITEM_ROW_item_lighting_lamp_24 {QLCG_BUILDING_ITEM_GENERATED_BASE+402,QLCG_ITEM_LIGHT,{"item_lighting_lamp_24","灯具",&item_meshes[402],{0.34,2.02,0.12},{-0.170981,0,-0.06},{0.170981,2.02,0.06},item_extension_5111_s,1,item_extension_5050_d,1,"house_3006","house_3006_yard_2_tea_promenade",QLCG_BUILDING_ITEM,&item_floor_lamp_house_3006_collision,4,0,qlcg_building_material_pool+136068,2,1},4580548,48,132,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
