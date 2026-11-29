/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_temple_1001_collision_scalars[]={
    0.25,0,0.75,-0.25,0.5,1.25,
};
static const uint8_t item_floor_lamp_temple_1001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{0,0,0,0,1,5,0},{0,3,0,0,1,5,0},
    {3,1,0,4,1,5,0},
};
static const uint8_t item_floor_lamp_temple_1001_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_floor_lamp_temple_1001_collision={item_floor_lamp_temple_1001_collision_scalars,item_floor_lamp_temple_1001_collision_boxes,item_floor_lamp_temple_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13816_s[]={{"socket_light_house_1",{0,0.746,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13816_d[]={{0,744,2}};
static const QlcgBuildingSocket item_extension_13821_s[]={{"socket_light_house_1",{0,1.156,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingSocket item_extension_13845_s[]={{"socket_light_house_1",{0,0.656,0},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lamp_63 {QLCG_BUILDING_ITEM_GENERATED_BASE+494,QLCG_ITEM_LIGHT,{"item_lighting_lamp_63","灯具",&item_meshes[494],{0.48,0.75,0.48},{-0.24,0,-0.24},{0.24,0.755,0.24},item_extension_13816_s,1,item_extension_13816_d,1,"temple_1001","temple_1001_room_1_round_terraces_socket_light_house_1",QLCG_BUILDING_ITEM,&item_floor_lamp_temple_1001_collision,3,0,qlcg_building_material_pool+191845,3,1},4963570,169,744,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
#define ITEM_ROW_item_lighting_lamp_65 {QLCG_BUILDING_ITEM_GENERATED_BASE+495,QLCG_ITEM_LIGHT,{"item_lighting_lamp_65","灯具",&item_meshes[495],{0.48,1.16,0.48},{-0.24,0,-0.24},{0.24,1.165,0.24},item_extension_13821_s,1,item_extension_13816_d,1,"temple_1001","temple_1001_room_1_tiled_hall_socket_light_house_1",QLCG_BUILDING_ITEM,&item_floor_lamp_temple_1001_collision,3,0,qlcg_building_material_pool+191845,3,4},4967086,169,744,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
#define ITEM_ROW_item_lighting_lamp_73 {QLCG_BUILDING_ITEM_GENERATED_BASE+496,QLCG_ITEM_LIGHT,{"item_lighting_lamp_73","灯具",&item_meshes[496],{0.48,0.66,0.48},{-0.24,0,-0.24},{0.24,0.665,0.24},item_extension_13845_s,1,item_extension_13816_d,1,"temple_1001","temple_1001_yard_1_water_stations_socket_light_house_1",QLCG_BUILDING_ITEM,&item_floor_lamp_temple_1001_collision,3,0,qlcg_building_material_pool+191845,3,1},4970602,169,744,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
