/* 自动生成的公共建筑物品 */
static const float item_gardening_flag_0001_collision_scalars[]={
    1.25,0.25,0,-0.25,0.5,0.75,0.125,-0.75,-1.25,
};
static const uint8_t item_gardening_flag_0001_collision_boxes[][7]={
    {0,1,1,1,2,1,0},{0,3,1,1,2,1,0},{3,2,0,4,2,1,0},{0,5,1,1,2,6,0},{5,5,1,1,2,6,0},
    {1,5,1,1,2,6,0},{3,5,1,1,2,6,0},{7,5,1,1,2,6,0},{8,5,1,1,2,6,0},{7,7,1,1,2,1,0},
};
static const uint8_t item_gardening_flag_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_gardening_flag_0001_collision={item_gardening_flag_0001_collision_scalars,item_gardening_flag_0001_collision_boxes,item_gardening_flag_0001_collision_indices,0};
static const QlcgBuildingDraw item_extension_58_d[]={{0,156,0},{156,60,2}};
static const QlcgBuildingSocket item_sites_664[]={{"socket_plant_yao_5ce151f50cb16251",{-0.57,0.162595,0.015},{0,0,0,1},NULL,0.47},{"socket_plant_yao_3225c0757b7d1fbc",{0.53,0.162595,0.015},{0,0,0,1},NULL,0.42}};
#define ITEM_ROW_item_gardening_garden_bed_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+664,QLCG_ITEM_GARDEN,{"item_gardening_garden_bed_6","种植畦",&item_meshes[664],{2.62,0.17,1.01},{-1.31,0,-0.505},{1.31,0.171595,0.505},item_sites_664,2,item_extension_58_d,2,"flag_0001","flag_0001_yard_1_seedbed_raised_earth",QLCG_BUILDING_ITEM,&item_gardening_flag_0001_collision,10,0,qlcg_building_material_pool+253152,3,1},5645458,90,216,0,0,0}
