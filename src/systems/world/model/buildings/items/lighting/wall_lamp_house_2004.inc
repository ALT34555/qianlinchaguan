/* 自动生成的公共建筑物品 */
static const float item_wall_lamp_house_2004_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_wall_lamp_house_2004_collision_boxes[][7]={
    {0,1,0,2,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_wall_lamp_house_2004_collision_indices[]={
    0,1,
};
static const QlcgBuildingColliderPool item_wall_lamp_house_2004_collision={item_wall_lamp_house_2004_collision_scalars,item_wall_lamp_house_2004_collision_boxes,item_wall_lamp_house_2004_collision_indices,0};
static const QlcgBuildingSocket item_extension_2522_s[]={{"socket_light_house_1",{0,0.13995,0.02385},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2522_d[]={{0,720,0}};
#define ITEM_ROW_item_lighting_oil_lamp_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+126,QLCG_ITEM_LIGHT,{"item_lighting_oil_lamp_3","油灯",&item_meshes[126],{0.16,0.43,0.24},{-0.081839,0,-0.11835},{0.081839,0.42885,0.11835},item_extension_2522_s,1,item_extension_2522_d,1,"house_2004","house_2004_room_2_loggia_bronze_oil_lantern",QLCG_BUILDING_ITEM,&item_wall_lamp_house_2004_collision,2,0,qlcg_building_material_pool+26402,6,1},1325524,284,720,0,0,0,.subtype=QLCG_ITEM_WALL_LAMP}
