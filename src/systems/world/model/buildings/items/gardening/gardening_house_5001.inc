/* 自动生成的公共建筑物品 */
static const float item_gardening_house_5001_collision_scalars[]={
    1.25,0,0.25,0.5,-0.25,
};
static const uint8_t item_gardening_house_5001_collision_boxes[][7]={
    {0,1,2,3,1,2,0},{4,1,0,3,1,2,0},
};
static const uint8_t item_gardening_house_5001_collision_indices[]={
    0,1,
};
static const QlcgBuildingColliderPool item_gardening_house_5001_collision={item_gardening_house_5001_collision_scalars,item_gardening_house_5001_collision_boxes,item_gardening_house_5001_collision_indices,0};
static const QlcgBuildingDraw item_extension_9369_d[]={{0,216,0}};
static const QlcgBuildingSocket item_sites_285[]={{"socket_plant_nong_6be0f3b4ae4bd39c",{-0.22,0.2015,0.04},{0,0,0,1},NULL,0.24},{"socket_plant_nong_7a4b14aa624edd92",{-0.59,0.2015,0.04},{0,0,0,1},NULL,0.24},{"socket_plant_nong_d2159555cea0efce",{-0.96,0.2015,0.04},{0,0,0,1},NULL,0.24},{"socket_plant_nong_9fb4f9c1327b5047",{0.15,0.2015,0.04},{0,0,0,1},NULL,0.24},{"socket_plant_nong_cccccfd454f71178",{0.52,0.2015,0.04},{0,0,0,1},NULL,0.24},{"socket_plant_nong_f4868f168c410b71",{0.89,0.2015,0.04},{0,0,0,1},NULL,0.24}};
#define ITEM_ROW_item_gardening_garden_bed_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+285,QLCG_ITEM_GARDEN,{"item_gardening_garden_bed_3","种植畦",&item_meshes[285],{2.64,0.23,0.6},{-1.32,0,-0.3},{1.32,0.23,0.3},item_sites_285,6,item_extension_9369_d,1,"house_5001","house_5001_yard_1_hotbed_protected_warming_bed",QLCG_BUILDING_ITEM,&item_gardening_house_5001_collision,2,0,qlcg_building_material_pool+167380,2,1},3418048,128,216,0,0,0}
