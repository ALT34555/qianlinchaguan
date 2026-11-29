/* 自动生成的公共建筑物品 */
static const float item_pendant_house_2006_collision_scalars[]={
    0.25,0,-0.25,0.5,0.125,
};
static const uint8_t item_pendant_house_2006_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{2,0,0,0,1,0,0},{1,2,3,0,1,0,0},{0,0,0,0,1,4,0},{0,2,0,0,1,4,0},
    {2,1,0,3,1,4,0},
};
static const uint8_t item_pendant_house_2006_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_pendant_house_2006_collision={item_pendant_house_2006_collision_scalars,item_pendant_house_2006_collision_boxes,item_pendant_house_2006_collision_indices,0};
static const QlcgBuildingSocket item_extension_3059_s[]={{"socket_light_house_1",{0.204568,-0.137519,0.153273},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3059_d[]={{0,60,0}};
static const QlcgBuildingSocket item_extension_3076_s[]={{"socket_light_house_1",{0.29,-0.0875,0.033},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3076_d[]={{0,36,0}};
#define ITEM_ROW_item_lighting_lamp_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+388,QLCG_ITEM_LIGHT,{"item_lighting_lamp_10","灯具",&item_meshes[388],{0.44,0.32,0.35},{-0.220922,0,-0.175368},{0.220922,0.322752,0.175368},item_extension_3059_s,1,item_extension_3059_d,1,"house_2006","house_2006_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_pendant_house_2006_collision,3,0,qlcg_building_material_pool+9231,1,1},4559116,22,60,0,0,0,.subtype=QLCG_ITEM_PENDANT}
#define ITEM_ROW_item_lighting_lamp_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+391,QLCG_ITEM_LIGHT,{"item_lighting_lamp_13","灯具",&item_meshes[391],{0.74,0.09,0.1},{-0.37,0,-0.05},{0.37,0.085,0.05},item_extension_3076_s,1,item_extension_3076_d,1,"house_2006","house_2006_yard_1_map_court",QLCG_BUILDING_ITEM,&item_pendant_house_2006_collision,3,0,qlcg_building_material_pool+54,1,4},4560484,24,36,0,0,0,.subtype=QLCG_ITEM_PENDANT}
