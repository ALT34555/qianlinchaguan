/* 自动生成的公共建筑物品 */
static const float item_pendant_tent_1005_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_pendant_tent_1005_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{2,0,0,0,1,0,0},{1,2,3,0,1,0,0},
};
static const uint8_t item_pendant_tent_1005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_tent_1005_collision={item_pendant_tent_1005_collision_scalars,item_pendant_tent_1005_collision_boxes,item_pendant_tent_1005_collision_indices,0};
static const QlcgBuildingSocket item_extension_14330_s[]={{"socket_light_house_1",{0,0.13,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14330_d[]={{0,180,2}};
#define ITEM_ROW_item_lighting_oil_lamp_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+477,QLCG_ITEM_LIGHT,{"item_lighting_oil_lamp_18","油灯",&item_meshes[477],{0.3,0.32,0.3},{-0.15,0,-0.15},{0.15,0.32,0.15},item_extension_14330_s,1,item_extension_14330_d,1,"tent_1005","tent_1005_room_1_guard",QLCG_BUILDING_ITEM,&item_pendant_tent_1005_collision,3,0,qlcg_building_material_pool+222195,2,1},4865830,47,180,0,0,0,.subtype=QLCG_ITEM_PENDANT}
