/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_temple_0003_collision_scalars[]={
    0.25,0,0.75,-0.25,0.5,
};
static const uint8_t item_floor_lamp_temple_0003_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_floor_lamp_temple_0003_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_floor_lamp_temple_0003_collision={item_floor_lamp_temple_0003_collision_scalars,item_floor_lamp_temple_0003_collision_boxes,item_floor_lamp_temple_0003_collision_indices,0};
static const QlcgBuildingSocket item_extension_13758_s[]={{"socket_light_house_1",{0,0.735,-0.00784},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13758_d[]={{0,405,2}};
#define ITEM_ROW_item_lighting_lamp_37 {QLCG_BUILDING_ITEM_GENERATED_BASE+457,QLCG_ITEM_LIGHT,{"item_lighting_lamp_37","灯具",&item_meshes[457],{0.51,0.73,0.5},{-0.25605,0,-0.25216},{0.25605,0.73,0.25216},item_extension_13758_s,1,item_extension_13758_d,1,"temple_0003","temple_0003_room_1_three_tables",QLCG_BUILDING_ITEM,&item_floor_lamp_temple_0003_collision,3,0,qlcg_building_material_pool+249246,1,1},4813840,73,405,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
