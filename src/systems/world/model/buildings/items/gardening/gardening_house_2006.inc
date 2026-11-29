/* 自动生成的公共建筑物品 */
static const float item_gardening_house_2006_collision_scalars[]={
    0.75,0.25,0,-0.25,0.5,
};
static const uint8_t item_gardening_house_2006_collision_boxes[][7]={
    {0,1,1,1,2,1,0},{0,3,1,1,2,1,0},{3,2,0,4,2,1,0},
};
static const uint8_t item_gardening_house_2006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_gardening_house_2006_collision={item_gardening_house_2006_collision_scalars,item_gardening_house_2006_collision_boxes,item_gardening_house_2006_collision_indices,0};
static const QlcgBuildingDraw item_extension_3082_d[]={{0,72,0}};
static const QlcgBuildingSocket item_sites_156[]={{"socket_plant_yao_cd19e5b9fa40899a",{-0.37,0.341,0.04},{0,0,0,1},NULL,0.55},{"socket_plant_yao_3ef647610660bed2",{0.34,0.341,-0.04},{0,0,0,1},NULL,0.62}};
#define ITEM_ROW_item_gardening_herb_bed_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+156,QLCG_ITEM_GARDEN,{"item_gardening_herb_bed_5","错排药床",&item_meshes[156],{1.58,0.34,0.74},{-0.79,0,-0.37},{0.79,0.3385,0.37},item_sites_156,2,item_extension_3082_d,1,"house_2006","house_2006_yard_1_herb_court",QLCG_BUILDING_ITEM,&item_gardening_house_2006_collision,3,0,qlcg_building_material_pool+232,2,1},1586200,48,72,0,0,0}
