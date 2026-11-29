/* 自动生成的公共建筑物品 */
static const float item_pendant_house_3001_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_pendant_house_3001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_pendant_house_3001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_house_3001_collision={item_pendant_house_3001_collision_scalars,item_pendant_house_3001_collision_boxes,item_pendant_house_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_3610_s[]={{"socket_light_house_1_02",{0,0.158,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3610_d[]={{0,144,0}};
#define ITEM_ROW_item_lighting_paper_lantern_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+162,QLCG_ITEM_LIGHT,{"item_lighting_paper_lantern_1","纸灯",&item_meshes[162],{0.24,0.58,0.23},{-0.12,0,-0.115},{0.12,0.583,0.115},item_extension_3610_s,1,item_extension_3610_d,1,"house_3001","house_3001_room_2_loft_paper_lamp",QLCG_BUILDING_ITEM,&item_pendant_house_3001_collision,3,0,qlcg_building_material_pool+60730,2,1},1600048,96,144,0,0,0,.subtype=QLCG_ITEM_PENDANT}
