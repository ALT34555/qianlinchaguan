/* 自动生成的公共建筑物品 */
static const float item_pendant_house_1006_collision_scalars[]={
    0.25,0,0.5,-0.25,0.75,
};
static const uint8_t item_pendant_house_1006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{3,0,0,0,1,2,0},{1,3,2,0,1,2,0},{0,0,0,0,1,4,0},{3,0,0,0,1,4,0},
    {1,3,2,0,1,4,0},
};
static const uint8_t item_pendant_house_1006_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_pendant_house_1006_collision={item_pendant_house_1006_collision_scalars,item_pendant_house_1006_collision_boxes,item_pendant_house_1006_collision_indices,0};
static const QlcgBuildingSocket item_extension_1305_s[]={{"socket_light_house_1",{0,-0.1,-0.002101},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1305_d[]={{0,60,0}};
static const QlcgBuildingSocket item_extension_1472_s[]={{"socket_light_house_1",{0,-0.1,-0.002005},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lamp_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+378,QLCG_ITEM_LIGHT,{"item_lighting_lamp_5","灯具",&item_meshes[378],{0.04,0.41,0.04},{-0.020923,0,-0.019899},{0.020923,0.41,0.019899},item_extension_1305_s,1,item_extension_1305_d,1,"house_1006","house_1006_room_1_wayfarer",QLCG_BUILDING_ITEM,&item_pendant_house_1006_collision,3,0,qlcg_building_material_pool+41497,1,1},4541500,22,60,0,0,0,.subtype=QLCG_ITEM_PENDANT}
#define ITEM_ROW_item_lighting_lamp_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+379,QLCG_ITEM_LIGHT,{"item_lighting_lamp_6","灯具",&item_meshes[379],{0.04,0.79,0.04},{-0.019972,0,-0.018995},{0.019972,0.79,0.018995},item_extension_1472_s,1,item_extension_1305_d,1,"house_1006","house_1006_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_pendant_house_1006_collision,3,0,qlcg_building_material_pool+9231,1,4},4541884,22,60,0,0,0,.subtype=QLCG_ITEM_PENDANT}
