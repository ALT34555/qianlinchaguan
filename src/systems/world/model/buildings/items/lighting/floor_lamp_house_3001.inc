/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_3001_collision_scalars[]={
    0.25,0,1,-0.25,0.5,
};
static const uint8_t item_floor_lamp_house_3001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_floor_lamp_house_3001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_3001_collision={item_floor_lamp_house_3001_collision_scalars,item_floor_lamp_house_3001_collision_boxes,item_floor_lamp_house_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_3720_s[]={{"socket_light_house_1",{0,0.86,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3720_d[]={{0,324,0}};
#define ITEM_ROW_item_lighting_stone_lantern_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+164,QLCG_ITEM_LIGHT,{"item_lighting_stone_lantern_2","石灯",&item_meshes[164],{0.45,1.04,0.45},{-0.225,0,-0.225},{0.225,1.0385,0.225},item_extension_3720_s,1,item_extension_3720_d,1,"house_3001","house_3001_yard_1_garden_stone_lamp_pedestal",QLCG_BUILDING_ITEM,&item_floor_lamp_house_3001_collision,3,0,qlcg_building_material_pool+145200,3,1},1611880,216,324,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
