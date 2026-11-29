/* 自动生成的公共建筑物品 */
static const float item_wall_lamp_house_1007_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_wall_lamp_house_1007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,3,0,0,0,2,0},{3,0,0,0,1,2,0},
};
static const uint8_t item_wall_lamp_house_1007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_wall_lamp_house_1007_collision={item_wall_lamp_house_1007_collision_scalars,item_wall_lamp_house_1007_collision_boxes,item_wall_lamp_house_1007_collision_indices,0};
static const QlcgBuildingSocket item_extension_1526_s[]={{"socket_light_house_1_2",{0,0.17,0.0995},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1526_d[]={{0,60,0}};
#define ITEM_ROW_item_lighting_crystal_lamp_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+80,QLCG_ITEM_LIGHT,{"item_lighting_crystal_lamp_1","门旁悬晶",&item_meshes[80],{0.26,0.39,0.34},{-0.128,0,-0.1725},{0.128,0.39,0.1725},item_extension_1526_s,1,item_extension_1526_d,1,"house_1007","house_1007_room_1_velvet_rest",QLCG_BUILDING_ITEM,&item_wall_lamp_house_1007_collision,4,0,qlcg_building_material_pool+3380,2,1},704416,48,60,0,0,0,.subtype=QLCG_ITEM_WALL_LAMP}
