/* 自动生成的公共建筑物品 */
static const float item_pendant_house_2005_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_pendant_house_2005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},
};
static const uint8_t item_pendant_house_2005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_pendant_house_2005_collision={item_pendant_house_2005_collision_scalars,item_pendant_house_2005_collision_boxes,item_pendant_house_2005_collision_indices,0};
static const QlcgBuildingSocket item_extension_2642_s[]={{"socket_light_house_2",{0,0.1892,0.1408},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2642_d[]={{0,492,0}};
static const QlcgBuildingSocket item_extension_2719_s[]={{"socket_light_house_1",{0,0.1634,0.1216},{0,0,0,1},NULL,0}};
#define ITEM_ROW_item_lighting_lantern_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+135,QLCG_ITEM_LIGHT,{"item_lighting_lantern_4","灯笼",&item_meshes[135],{0.27,0.62,0.3},{-0.13332,0,-0.1496},{0.13332,0.616,0.1496},item_extension_2642_s,1,item_extension_2642_d,1,"house_2005","house_2005_room_1_main_glazed_lantern",QLCG_BUILDING_ITEM,&item_pendant_house_2005_collision,3,0,qlcg_building_material_pool+26961,3,1},1421440,244,492,0,0,0,.subtype=QLCG_ITEM_PENDANT}
#define ITEM_ROW_item_lighting_lantern_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+141,QLCG_ITEM_LIGHT,{"item_lighting_lantern_5","灯笼",&item_meshes[141],{0.23,0.53,0.26},{-0.11514,0,-0.1292},{0.11514,0.532,0.1292},item_extension_2719_s,1,item_extension_2642_d,1,"house_2005","house_2005_room_2_reading_glazed_lantern",QLCG_BUILDING_ITEM,&item_pendant_house_2005_collision,3,0,qlcg_building_material_pool+26961,3,1},1461904,244,492,0,0,0,.subtype=QLCG_ITEM_PENDANT}
