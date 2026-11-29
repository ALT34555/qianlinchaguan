/* 自动生成的公共建筑物品 */
static const float item_gardening_house_4006_collision_scalars[]={
    0.75,0.25,0,-0.25,0.5,
};
static const uint8_t item_gardening_house_4006_collision_boxes[][7]={
    {0,1,1,1,2,1,0},{0,3,1,1,2,1,0},{3,2,0,4,2,1,0},
};
static const uint8_t item_gardening_house_4006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_gardening_house_4006_collision={item_gardening_house_4006_collision_scalars,item_gardening_house_4006_collision_boxes,item_gardening_house_4006_collision_indices,0};
static const QlcgBuildingDraw item_extension_8173_d[]={{0,216,2},{216,36,0}};
static const QlcgBuildingSocket item_sites_667[]={{"socket_plant_yao_360bca31928dc196",{-0.3,0.224,0},{0,0,0,1},NULL,0.33},{"socket_plant_yao_dd46896c165f349f",{0.3,0.224,0},{0,0,0,1},NULL,0.33}};
#define ITEM_ROW_item_gardening_planter_68 {QLCG_BUILDING_ITEM_GENERATED_BASE+667,QLCG_ITEM_GARDEN,{"item_gardening_planter_68","湿生石槽",&item_meshes[667],{1.24,0.27,0.77},{-0.62,0,-0.385},{0.62,0.27,0.385},item_sites_667,2,item_extension_8173_d,2,"house_4006","house_4006_yard_1_herb_terraces_stone_basin_floor",QLCG_BUILDING_ITEM,&item_gardening_house_4006_collision,3,0,qlcg_building_material_pool+136278,4,1},5649490,140,252,0,0,0}
