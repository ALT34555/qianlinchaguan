/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_tent_1002_collision_scalars[]={
    0.25,0,1.25,-0.25,0.5,
};
static const uint8_t item_floor_lamp_tent_1002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_floor_lamp_tent_1002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_floor_lamp_tent_1002_collision={item_floor_lamp_tent_1002_collision_scalars,item_floor_lamp_tent_1002_collision_boxes,item_floor_lamp_tent_1002_collision_indices,0};
static const QlcgBuildingSocket item_extension_14163_s[]={{"socket_light_house_1",{0.082,1.22,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14163_d[]={{0,474,2}};
#define ITEM_ROW_item_lighting_oil_lamp_21 {QLCG_BUILDING_ITEM_GENERATED_BASE+501,QLCG_ITEM_LIGHT,{"item_lighting_oil_lamp_21","油灯",&item_meshes[501],{0.28,1.2,0.29},{-0.137903,0,-0.145},{0.137903,1.201865,0.145},item_extension_14163_s,1,item_extension_14163_d,1,"tent_1002","tent_1002_room_1_headquarters_socket_light_house_1",QLCG_BUILDING_ITEM,&item_floor_lamp_tent_1002_collision,3,0,qlcg_building_material_pool+253188,3,1},5001898,122,474,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
