/* 自动生成的公共建筑物品 */
static const float item_gardening_house_1004_collision_scalars[]={
    0.25,1.75,1.25,0,0.5,-0.75,0.75,-0.25,-1.25,-1.75,2,1.5,
};
static const uint8_t item_gardening_house_1004_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,2,0,0,3,4,0},{5,6,0,0,3,4,0},{5,0,0,0,3,4,0},{5,7,0,0,3,4,0},
    {5,5,0,0,3,4,0},{5,8,0,0,3,4,0},{0,9,2,0,3,4,0},{8,3,0,10,3,4,0},{2,2,0,0,3,4,0},
    {2,6,0,0,3,4,0},{2,0,0,0,3,4,0},{2,7,0,0,3,4,0},{2,5,0,0,3,4,0},{2,8,0,0,3,4,0},
    {6,3,0,11,3,4,0},{3,3,4,11,3,0,0},
};
static const uint8_t item_gardening_house_1004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
};
static const QlcgBuildingColliderPool item_gardening_house_1004_collision={item_gardening_house_1004_collision_scalars,item_gardening_house_1004_collision_boxes,item_gardening_house_1004_collision_indices,0};
static const QlcgBuildingDraw item_extension_1125_d[]={{0,216,0}};
static const QlcgBuildingSocket item_sites_54[]={{"socket_plant_yao_56280552305ff0af",{-0.4,0.35,-0.48},{0,0,0,1},NULL,0.45},{"socket_plant_yao_f3bf125313f6a8d5",{-0.4,0.35,-1.21},{0,0,0,1},NULL,0.45},{"socket_plant_yao_5c184c05760cc8b2",{-0.4,0.35,0.37},{0,0,0,1},NULL,0.45},{"socket_plant_yao_7558960676d31146",{-0.4,0.35,1.18},{0,0,0,1},NULL,0.45},{"socket_plant_yao_5b24226694b695ac",{0.4,0.35,-0.48},{0,0,0,1},NULL,0.36},{"socket_plant_yao_1c5e57d6886ceb0b",{0.4,0.35,-1.21},{0,0,0,1},NULL,0.36},{"socket_plant_yao_4219a93117c81400",{0.4,0.35,0.37},{0,0,0,1},NULL,0.36},{"socket_plant_yao_3e3db651f40d9abf",{0.4,0.35,1.18},{0,0,0,1},NULL,0.36}};
#define ITEM_ROW_item_gardening_herb_bed_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+54,QLCG_ITEM_GARDEN,{"item_gardening_herb_bed_1","药圃",&item_meshes[54],{2.05,0.43,3.72},{-1.025,0,-1.86},{1.025,0.43,1.86},item_sites_54,8,item_extension_1125_d,1,"house_1004","house_1004_yard_1_herbs_terracotta_herb_bed",QLCG_BUILDING_ITEM,&item_gardening_house_1004_collision,17,0,qlcg_building_material_pool+194870,2,1},494716,120,216,0,0,0}
