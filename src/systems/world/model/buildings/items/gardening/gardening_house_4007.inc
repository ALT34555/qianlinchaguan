/* 自动生成的公共建筑物品 */
static const float item_gardening_house_4007_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_gardening_house_4007_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_gardening_house_4007_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_gardening_house_4007_collision={item_gardening_house_4007_collision_scalars,item_gardening_house_4007_collision_boxes,item_gardening_house_4007_collision_indices,0};
static const QlcgBuildingDraw item_extension_8664_d[]={{0,72,0}};
static const QlcgBuildingSocket item_sites_421[]={{"socket_plant_cao_c086ebd5a90bd673",{0,0.286,0},{0,0,0,1},NULL,0.37},{"socket_plant_hua_87b22f8e1e00d067",{0,0.286,0},{0,0,0,1},NULL,0.37},{"socket_plant_yao_48b7d30cc475b81e",{0,0.286,0},{0,0,0,1},NULL,0.37}};
static const QlcgBuildingDraw item_extension_8934_d[]={{0,240,0}};
static const QlcgBuildingSocket item_sites_423[]={{"socket_plant_hua_ca14df28f5415b79",{0,0.282,0},{0,0,0,1},NULL,0.43}};
#define ITEM_ROW_item_gardening_planter_16 {QLCG_BUILDING_ITEM_GENERATED_BASE+421,QLCG_ITEM_GARDEN,{"item_gardening_planter_16","种植槽",&item_meshes[421],{0.8,0.29,0.5},{-0.4,0,-0.25},{0.4,0.2855,0.25},item_sites_421,3,item_extension_8664_d,1,"house_4007","house_4007_yard_1_crystal_path",QLCG_BUILDING_ITEM,&item_gardening_house_4007_collision,3,0,qlcg_building_material_pool+232,2,1},4658068,48,72,0,0,0}
#define ITEM_ROW_item_gardening_planter_18 {QLCG_BUILDING_ITEM_GENERATED_BASE+423,QLCG_ITEM_GARDEN,{"item_gardening_planter_18","种植槽",&item_meshes[423],{0.52,0.33,0.52},{-0.26,0,-0.26},{0.26,0.33,0.26},item_sites_423,1,item_extension_8934_d,1,"house_4007","house_4007_room_4_observation_tower",QLCG_BUILDING_ITEM,&item_gardening_house_4007_collision,3,0,qlcg_building_material_pool+201524,2,1},4659868,66,240,0,0,0}
