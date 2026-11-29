/* 自动生成的公共建筑物品 */
static const float item_pendant_house_3006_collision_scalars[]={
    0.25,0,0.5,-0.25,0.75,
};
static const uint8_t item_pendant_house_3006_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{3,0,0,0,1,2,0},{1,3,2,0,1,2,0},{1,0,2,0,1,4,0},{1,3,2,0,1,4,0},
};
static const uint8_t item_pendant_house_3006_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_pendant_house_3006_collision={item_pendant_house_3006_collision_scalars,item_pendant_house_3006_collision_boxes,item_pendant_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_4992_s[]={{"socket_light_house_2",{0,-0.1,-0.002101},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4992_d[]={{0,60,0}};
static const QlcgBuildingSocket item_extension_5041_s[]={{"socket_light_house_2",{0,-0.1,-0.002005},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lamp_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+399,QLCG_ITEM_LIGHT,{"item_lighting_lamp_18","灯具",&item_meshes[399],{0.04,0.56,0.04},{-0.020923,0,-0.019899},{0.020923,0.56,0.019899},item_extension_4992_s,1,item_extension_4992_d,1,"house_3006","house_3006_room_3_jade_tower",QLCG_BUILDING_ITEM,&item_pendant_house_3006_collision,3,0,qlcg_building_material_pool+41497,1,1},4578940,22,60,0,0,0,.subtype=QLCG_ITEM_PENDANT}
#define ITEM_ROW_item_lighting_lamp_19 {QLCG_BUILDING_ITEM_GENERATED_BASE+400,QLCG_ITEM_LIGHT,{"item_lighting_lamp_19","灯具",&item_meshes[400],{0.04,0.79,0.04},{-0.019972,0,-0.018995},{0.019972,0.79,0.018995},item_extension_5041_s,1,item_extension_4992_d,1,"house_3006","house_3006_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_pendant_house_3006_collision,2,0,qlcg_building_material_pool+9231,1,4},4579324,22,60,0,0,0,.subtype=QLCG_ITEM_PENDANT}
