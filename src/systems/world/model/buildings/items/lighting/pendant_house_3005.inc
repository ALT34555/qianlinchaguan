/* 自动生成的公共建筑物品 */
static const float item_pendant_house_3005_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_pendant_house_3005_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_pendant_house_3005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_house_3005_collision={item_pendant_house_3005_collision_scalars,item_pendant_house_3005_collision_boxes,item_pendant_house_3005_collision_indices,0};
static const QlcgBuildingSocket item_extension_4632_s[]={{"socket_light_house_1",{0,0.135,0.0864},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4632_d[]={{0,288,0}};
#define ITEM_ROW_item_lighting_lantern_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+202,QLCG_ITEM_LIGHT,{"item_lighting_lantern_7","灯笼",&item_meshes[202],{0.19,0.34,0.17},{-0.0972,0,-0.0864},{0.0972,0.3366,0.0864},item_extension_4632_s,1,item_extension_4632_d,1,"house_3005","house_3005_yard_1_cistern_panel_lantern",QLCG_BUILDING_ITEM,&item_pendant_house_3005_collision,3,0,qlcg_building_material_pool+51798,4,1},2338720,192,288,0,0,0,.subtype=QLCG_ITEM_PENDANT}
