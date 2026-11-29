/* 自动生成的公共建筑物品 */
static const float item_gardening_temple_0003_collision_scalars[]={
    0.75,1.75,0.25,0,0.5,1.25,-0.25,-0.75,-1.25,-1.75,1.5,0.35,
    1,
};
static const uint8_t item_gardening_temple_0003_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{0,5,2,2,3,4,0},{0,0,2,2,3,4,0},{0,2,2,2,3,4,0},{0,6,2,2,3,4,0},
    {0,7,2,2,3,4,0},{0,8,2,2,3,4,0},{0,9,2,2,3,4,0},{6,9,0,2,3,4,0},{7,2,2,1,3,4,0},
    {3,3,4,10,2,4,0},{3,1,4,2,3,4,0},{4,0,4,2,3,4,0},{2,2,2,2,2,11,0},{2,6,2,2,2,11,0},
    {2,7,2,2,3,4,0},{6,7,2,2,3,4,0},{7,3,2,12,3,4,0},{6,3,2,4,2,11,0},{6,0,2,2,3,4,0},
};
static const uint8_t item_gardening_temple_0003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,3,4,5,14,15,16,17,18,19,
};
static const QlcgBuildingColliderPool item_gardening_temple_0003_collision={item_gardening_temple_0003_collision_scalars,item_gardening_temple_0003_collision_boxes,item_gardening_temple_0003_collision_indices,0};
static const QlcgBuildingDraw item_extension_13773_d[]={{0,216,2}};
static const QlcgBuildingSocket item_sites_561[]={{"socket_plant_yao_f2c01e05fb6feb4e",{-0.12,0.31,-1.11},{0,0,0,1},NULL,0.65},{"socket_plant_yao_885599d3f91a3e05",{-0.12,0.31,0.32},{0,0,0,1},NULL,0.65},{"socket_plant_yao_c661f434640a5efc",{0.14,0.31,-0.4},{0,0,0,1},NULL,0.65},{"socket_plant_yao_3b65a477e3bd6e6c",{0.14,0.31,1.06},{0,0,0,1},NULL,0.65}};
static const QlcgBuildingDraw item_extension_13786_d[]={{0,240,2}};
static const QlcgBuildingSocket item_sites_562[]={{"socket_plant_yao_06188d442f99ec4b",{-0.19,0.34,0.04},{0,0,0,1},NULL,0.6},{"socket_plant_yao_792ce050577c21db",{0.29,0.34,-0.21},{0,0,0,1},NULL,0.55}};
#define ITEM_ROW_item_gardening_herb_bed_34 {QLCG_BUILDING_ITEM_GENERATED_BASE+561,QLCG_ITEM_GARDEN,{"item_gardening_herb_bed_34","砂壤苗床",&item_meshes[561],{1.18,0.42,3.16},{-0.59,0,-1.58},{0.59,0.42,1.58},item_sites_561,4,item_extension_13773_d,1,"temple_0003","temple_0003_yard_1_herb_troughs",QLCG_BUILDING_ITEM,&item_gardening_temple_0003_collision,12,0,qlcg_building_material_pool+125,2,1},5420386,128,216,0,0,0}
#define ITEM_ROW_item_gardening_flower_bed_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+562,QLCG_ITEM_GARDEN,{"item_gardening_flower_bed_3","八角种植床",&item_meshes[562],{1.92,0.46,1.92},{-0.96,0,-0.96},{0.96,0.46,0.96},item_sites_562,2,item_extension_13786_d,1,"temple_0003","temple_0003_yard_1_scent_niches",QLCG_BUILDING_ITEM,&item_gardening_temple_0003_collision,11,0,qlcg_building_material_pool+249945,2,13},5422354,50,240,0,0,0}
