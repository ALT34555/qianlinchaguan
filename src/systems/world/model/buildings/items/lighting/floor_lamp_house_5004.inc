/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_5004_collision_scalars[]={
    0.25,1.75,2,-0.25,0,0.5,
};
static const uint8_t item_floor_lamp_house_5004_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,4,0,5,1,2,0},{0,0,0,0,4,2,0},{0,3,0,0,4,2,0},
    {3,4,0,5,4,2,0},
};
static const uint8_t item_floor_lamp_house_5004_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_5004_collision={item_floor_lamp_house_5004_collision_scalars,item_floor_lamp_house_5004_collision_boxes,item_floor_lamp_house_5004_collision_indices,0};
static const QlcgBuildingSocket item_extension_11300_s[]={{"socket_light_house_1_01",{0,1.81,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_11300_d[]={{0,180,0}};
#define ITEM_ROW_item_lighting_lamp_25 {QLCG_BUILDING_ITEM_GENERATED_BASE+435,QLCG_ITEM_LIGHT,{"item_lighting_lamp_25","灯具",&item_meshes[435],{0.26,1.96,0.26},{-0.13,0,-0.13},{0.13,1.9575,0.13},item_extension_11300_s,1,item_extension_11300_d,1,"house_5004","house_5004_yard_2_sail_loft_socket_light_house_1_01",QLCG_BUILDING_ITEM,&item_floor_lamp_house_5004_collision,6,0,qlcg_building_material_pool+8,1,1},4725700,120,180,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
