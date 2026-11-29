/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_tent_1005_collision_scalars[]={
    0.25,0,1.75,-0.25,0.5,1.85,
};
static const uint8_t item_floor_lamp_tent_1005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{0,0,0,0,2,5,0},{0,3,0,0,2,5,0},
    {3,1,0,4,2,5,0},
};
static const uint8_t item_floor_lamp_tent_1005_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_floor_lamp_tent_1005_collision={item_floor_lamp_tent_1005_collision_scalars,item_floor_lamp_tent_1005_collision_boxes,item_floor_lamp_tent_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_14367_s[]={{"socket_light_house_1",{0,1.79,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14367_d[]={{0,204,2}};
#define ITEM_ROW_item_lighting_lamp_54 {QLCG_BUILDING_ITEM_GENERATED_BASE+479,QLCG_ITEM_LIGHT,{"item_lighting_lamp_54","灯具",&item_meshes[479],{0.38,1.78,0.38},{-0.19,0,-0.19},{0.19,1.78,0.19},item_extension_14367_s,1,item_extension_14367_d,1,"tent_1005","tent_1005_yard_1_mess",QLCG_BUILDING_ITEM,&item_floor_lamp_tent_1005_collision,6,0,qlcg_building_material_pool+245349,2,1},4874314,54,204,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
