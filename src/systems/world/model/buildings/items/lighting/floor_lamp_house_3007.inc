/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_3007_collision_scalars[]={
    0.25,0,2,-0.25,1.75,1.5,
};
static const uint8_t item_floor_lamp_house_3007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,4,0},{3,3,0,0,1,5,0},{3,0,0,0,1,4,0},
};
static const uint8_t item_floor_lamp_house_3007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_3007_collision={item_floor_lamp_house_3007_collision_scalars,item_floor_lamp_house_3007_collision_boxes,item_floor_lamp_house_3007_collision_indices,0};
static const QlcgBuildingSocket item_extension_5621_s[]={{"socket_light_house_2_2",{0,1.68,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_5621_d[]={{0,312,0}};
#define ITEM_ROW_item_lighting_crystal_lamp_21 {QLCG_BUILDING_ITEM_GENERATED_BASE+216,QLCG_ITEM_LIGHT,{"item_lighting_crystal_lamp_21","切晶灯座",&item_meshes[216],{0.38,1.88,0.38},{-0.19,0,-0.19},{0.19,1.88,0.19},item_extension_5621_s,1,item_extension_5621_d,1,"house_3007","house_3007_yard_2_concert_court",QLCG_BUILDING_ITEM,&item_floor_lamp_house_3007_collision,4,0,qlcg_building_material_pool+71967,3,1},2490928,126,312,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
