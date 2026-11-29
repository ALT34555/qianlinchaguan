/* 自动生成的公共建筑物品 */
static const float item_pendant_tent_2007_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_pendant_tent_2007_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_pendant_tent_2007_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_tent_2007_collision={item_pendant_tent_2007_collision_scalars,item_pendant_tent_2007_collision_boxes,item_pendant_tent_2007_collision_indices,0};
static const QlcgBuildingSocket item_extension_14609_s[]={{"socket_light_house_1",{0,0.1188,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14609_d[]={{0,1704,2}};
#define ITEM_ROW_item_lighting_lantern_41 {QLCG_BUILDING_ITEM_GENERATED_BASE+1264,QLCG_ITEM_LIGHT,{"item_lighting_lantern_41","六角行灯",&item_meshes[1261],{0.18,0.33,0.21},{-0.090538,0,-0.104544},{0.090538,0.325343,0.104544},item_extension_14609_s,1,item_extension_14609_d,1,"tent_2007","tent_2007_room_1_lantern_way",QLCG_BUILDING_ITEM,&item_pendant_tent_2007_collision,3,0,qlcg_building_material_pool+221202,4,1},9293626,519,1704,0,0,0,.subtype=QLCG_ITEM_PENDANT}
