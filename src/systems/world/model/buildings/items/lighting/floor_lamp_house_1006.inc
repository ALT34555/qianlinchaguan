/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_1006_collision_scalars[]={
    -0.25,0.25,0,2,0.5,1.75,
};
static const uint8_t item_floor_lamp_house_1006_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,0,1,1,2,3,0},{2,1,4,1,5,3,0},{2,0,4,1,5,3,0},
};
static const uint8_t item_floor_lamp_house_1006_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_1006_collision={item_floor_lamp_house_1006_collision_scalars,item_floor_lamp_house_1006_collision_boxes,item_floor_lamp_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1520_s[]={{"socket_light_house_1",{0.273997,1.67,-0.003961},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1520_d[]={{0,168,0}};
#define ITEM_ROW_item_lighting_lamp_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+380,QLCG_ITEM_LIGHT,{"item_lighting_lamp_7","灯具",&item_meshes[380],{0.61,2.06,0.15},{-0.303997,0,-0.076039},{0.303997,2.06,0.076039},item_extension_1520_s,1,item_extension_1520_d,1,"house_1006","house_1006_yard_1_bamboo_court",QLCG_BUILDING_ITEM,&item_floor_lamp_house_1006_collision,4,0,qlcg_building_material_pool+32074,2,1},4542268,60,168,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
