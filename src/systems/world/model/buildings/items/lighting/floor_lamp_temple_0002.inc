/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_temple_0002_collision_scalars[]={
    0.25,0,1,-0.25,0.5,0.75,
};
static const uint8_t item_floor_lamp_temple_0002_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{0,0,0,0,1,5,0},{0,3,0,0,1,5,0},
    {3,1,0,4,1,5,0},
};
static const uint8_t item_floor_lamp_temple_0002_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_floor_lamp_temple_0002_collision={item_floor_lamp_temple_0002_collision_scalars,item_floor_lamp_temple_0002_collision_boxes,item_floor_lamp_temple_0002_collision_indices,0};
static const QlcgBuildingSocket item_extension_13740_s[]={{"socket_light_house_1",{0,1.06,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13740_d[]={{0,264,2}};
static const QlcgBuildingSocket item_extension_13749_s[]={{"socket_light_house_1",{0,0.8,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lamp_27 {QLCG_BUILDING_ITEM_GENERATED_BASE+454,QLCG_ITEM_LIGHT,{"item_lighting_lamp_27","灯具",&item_meshes[454],{0.44,1.06,0.44},{-0.22,0,-0.22},{0.22,1.055,0.22},item_extension_13740_s,1,item_extension_13740_d,1,"temple_0002","temple_0002_room_1_suspended_aperture",QLCG_BUILDING_ITEM,&item_floor_lamp_temple_0002_collision,3,0,qlcg_building_material_pool+250672,1,1},4803964,66,264,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
#define ITEM_ROW_item_lighting_lamp_29 {QLCG_BUILDING_ITEM_GENERATED_BASE+456,QLCG_ITEM_LIGHT,{"item_lighting_lamp_29","灯具",&item_meshes[456],{0.44,0.8,0.44},{-0.22,0,-0.22},{0.22,0.795,0.22},item_extension_13749_s,1,item_extension_13740_d,1,"temple_0002","temple_0002_yard_1_lamp_walk",QLCG_BUILDING_ITEM,&item_floor_lamp_temple_0002_collision,3,0,qlcg_building_material_pool+250672,1,4},4812520,66,264,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
