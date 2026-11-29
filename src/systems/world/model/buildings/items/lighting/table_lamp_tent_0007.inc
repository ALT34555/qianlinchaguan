/* 自动生成的公共建筑物品 */
static const float item_table_lamp_tent_0007_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_table_lamp_tent_0007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},{0,0,0,0,1,0,0},{0,3,0,0,1,0,0},
    {3,1,0,2,1,0,0},
};
static const uint8_t item_table_lamp_tent_0007_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_table_lamp_tent_0007_collision={item_table_lamp_tent_0007_collision_scalars,item_table_lamp_tent_0007_collision_boxes,item_table_lamp_tent_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_14114_s[]={{"socket_light_house_1",{0,0.18,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14114_d[]={{0,1704,2}};
static const QlcgBuildingSocket item_extension_14110_s[]={{"socket_light_house_1",{0,0.17,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14110_d[]={{0,672,2}};
#define ITEM_ROW_item_lighting_lantern_15 {QLCG_BUILDING_ITEM_GENERATED_BASE+335,QLCG_ITEM_LIGHT,{"item_lighting_lantern_15","六角行灯",&item_meshes[335],{0.27,0.49,0.32},{-0.137178,0,-0.1584},{0.137178,0.492944,0.1584},item_extension_14114_s,1,item_extension_14114_d,1,"tent_0007","tent_0007_room_1_twin_sail",QLCG_BUILDING_ITEM,&item_table_lamp_tent_0007_collision,3,0,qlcg_building_material_pool+221202,4,1},4327312,519,1704,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
#define ITEM_ROW_item_lighting_lamp_51 {QLCG_BUILDING_ITEM_GENERATED_BASE+470,QLCG_ITEM_LIGHT,{"item_lighting_lamp_51","暖光小灯",&item_meshes[470],{0.29,0.33,0.29},{-0.143,0,-0.143},{0.143,0.329,0.143},item_extension_14110_s,1,item_extension_14110_d,1,"tent_0007","tent_0007_room_1_moonlit_bard",QLCG_BUILDING_ITEM,&item_table_lamp_tent_0007_collision,3,0,qlcg_building_material_pool+250560,4,4},4844470,185,672,0,0,0,.subtype=QLCG_ITEM_TABLE_LAMP}
