/* 自动生成的公共建筑物品 */
static const float item_floor_lamp_house_4007_collision_scalars[]={
    0.25,0,2,-0.25,0.5,1.75,2.25,
};
static const uint8_t item_floor_lamp_house_4007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{1,1,4,4,5,6,0},
};
static const uint8_t item_floor_lamp_house_4007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_floor_lamp_house_4007_collision={item_floor_lamp_house_4007_collision_scalars,item_floor_lamp_house_4007_collision_boxes,item_floor_lamp_house_4007_collision_indices,0};
static const QlcgBuildingSocket item_extension_8911_s[]={{"socket_light_house_1_01",{0,2.07,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_8911_d[]={{0,252,0}};
#define ITEM_ROW_item_lighting_lamp_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+279,QLCG_ITEM_LIGHT,{"item_lighting_lamp_1","灯具",&item_meshes[279],{0.3,2.27,0.27},{-0.15,0,-0.135},{0.15,2.265,0.135},item_extension_8911_s,1,item_extension_8911_d,1,"house_4007","house_4007_yard_2_lantern_concert_side_gallery_lamp",QLCG_BUILDING_ITEM,&item_floor_lamp_house_4007_collision,4,0,qlcg_building_material_pool+253054,4,1},3342184,168,252,0,0,0,.subtype=QLCG_ITEM_FLOOR_LAMP}
