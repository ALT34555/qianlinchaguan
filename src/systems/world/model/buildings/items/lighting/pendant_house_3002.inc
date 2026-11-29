/* 自动生成的公共建筑物品 */
static const float item_pendant_house_3002_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_pendant_house_3002_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_pendant_house_3002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_house_3002_collision={item_pendant_house_3002_collision_scalars,item_pendant_house_3002_collision_boxes,item_pendant_house_3002_collision_indices,0};
static const QlcgBuildingSocket item_extension_3905_s[]={{"socket_light_house_1",{0,0.1875,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3905_d[]={{0,252,0}};
#define ITEM_ROW_item_lighting_paper_lantern_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+172,QLCG_ITEM_LIGHT,{"item_lighting_paper_lantern_4","纸灯",&item_meshes[172],{0.26,0.37,0.27},{-0.13,0,-0.135},{0.13,0.375,0.135},item_extension_3905_s,1,item_extension_3905_d,1,"house_3002","house_3002_yard_1_well_paper_lamp",QLCG_BUILDING_ITEM,&item_pendant_house_3002_collision,3,0,qlcg_building_material_pool+40,2,1},1894840,168,252,0,0,0,.subtype=QLCG_ITEM_PENDANT}
