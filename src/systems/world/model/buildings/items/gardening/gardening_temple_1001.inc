/* 自动生成的公共建筑物品 */
static const float item_gardening_temple_1001_collision_scalars[]={
    0,2.25,1,0.25,0.5,-0.75,1.75,1.25,0.75,-0.25,-1.25,-1.75,
    -2.25,2,0.35,1.5,0.6,
};
static const uint8_t item_gardening_temple_1001_collision_boxes[][7]={
    {0,1,2,3,0,4,0},{5,6,3,3,0,4,0},{5,7,3,3,0,4,0},{5,8,3,3,0,4,0},{5,3,3,3,0,4,0},
    {5,9,3,3,0,4,0},{5,5,3,3,0,4,0},{5,10,3,3,0,4,0},{5,11,3,3,0,4,0},{0,12,2,3,0,4,0},
    {8,6,3,3,0,4,0},{8,7,3,3,0,4,0},{8,8,3,3,0,4,0},{8,3,3,3,0,4,0},{8,9,3,3,0,4,0},
    {8,5,3,3,0,4,0},{8,10,3,3,0,4,0},{8,11,3,3,0,4,0},{0,0,4,13,3,14,0},{0,6,2,3,0,4,0},
    {0,11,2,3,0,4,0},{0,0,4,15,4,16,0},{5,0,3,4,0,3,0},{0,5,4,3,0,3,0},{0,8,4,3,0,3,0},
    {8,3,3,3,0,3,0},{8,9,3,3,0,3,0},{3,3,3,3,3,14,0},{0,9,4,3,3,14,0},{8,5,3,3,3,14,0},
    {8,8,3,3,3,14,0},{9,3,3,3,3,14,0},{5,8,3,3,3,14,0},{5,5,3,3,3,14,0},
};
static const uint8_t item_gardening_temple_1001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,2,3,4,5,
    6,7,20,11,12,13,14,15,16,21,22,23,24,25,26,27,28,29,30,31,32,33,
};
static const QlcgBuildingColliderPool item_gardening_temple_1001_collision={item_gardening_temple_1001_collision_scalars,item_gardening_temple_1001_collision_boxes,item_gardening_temple_1001_collision_indices,0};
static const QlcgBuildingDraw item_extension_13870_d[]={{0,396,2}};
static const QlcgBuildingSocket item_sites_677[]={{"socket_plant_cao_13668dfe114d2150",{-0.25,0.326,-1.6539},{0,0,0,1},NULL,0.62},{"socket_plant_cao_6e66fd29596f457b",{-0.25,0.326,1.1939},{0,0,0,1},NULL,0.58},{"socket_plant_cao_61062a15af8abe24",{0.25,0.326,-1.1939},{0,0,0,1},NULL,0.62},{"socket_plant_cao_90d40be0db7c9988",{0.25,0.326,1.6539},{0,0,0,1},NULL,0.58},{"socket_plant_hua_82c5bd73518df4d2",{-0.25,0.326,-0.23},{0,0,0,1},NULL,0.51},{"socket_plant_hua_9e4e188612fba7a7",{0.25,0.326,0.23},{0,0,0,1},NULL,0.51}};
static const QlcgBuildingSocket item_sites_678[]={{"socket_plant_cao_4e27e660471082a3",{0,0.466,0},{0,0,0,1},NULL,0.56},{"socket_plant_hua_46ecc17d9d8b6743",{-0.25,0.466,-1.2885},{0,0,0,1},NULL,0.58},{"socket_plant_hua_1484ebe20319bc68",{-0.25,0.466,0.8285},{0,0,0,1},NULL,0.49},{"socket_plant_hua_4d1f17d2fed2106d",{0.25,0.466,-0.8285},{0,0,0,1},NULL,0.58},{"socket_plant_hua_3e138ca2c67f5704",{0.25,0.466,1.2885},{0,0,0,1},NULL,0.49}};
static const QlcgBuildingDraw item_extension_13872_d[]={{0,96,2}};
static const QlcgBuildingSocket item_sites_679[]={{"socket_plant_hua_5b9d83eaa768ad24",{0,0.24,0},{0,0,0,1},NULL,1.48}};
#define ITEM_ROW_item_gardening_planter_76 {QLCG_BUILDING_ITEM_GENERATED_BASE+677,QLCG_ITEM_GARDEN,{"item_gardening_planter_76","兰蕨种床",&item_meshes[677],{1.68,0.46,4.91},{-0.84,0,-2.455},{0.84,0.456,2.455},item_sites_677,6,item_extension_13870_d,1,"temple_1001","temple_1001_yard_1_herb_beds",QLCG_BUILDING_ITEM,&item_gardening_temple_1001_collision,19,0,qlcg_building_material_pool+247187,6,1},5674300,264,396,0,0,0}
#define ITEM_ROW_item_gardening_planter_77 {QLCG_BUILDING_ITEM_GENERATED_BASE+678,QLCG_ITEM_GARDEN,{"item_gardening_planter_77","兰蕨种床",&item_meshes[678],{1.59,0.6,3.65},{-0.795,0,-1.825},{0.795,0.596,1.825},item_sites_678,5,item_extension_13870_d,1,"temple_1001","temple_1001_yard_1_herb_beds",QLCG_BUILDING_ITEM,&item_gardening_temple_1001_collision,15,0,qlcg_building_material_pool+247187,6,20},5678260,264,396,0,0,0}
#define ITEM_ROW_item_gardening_planter_78 {QLCG_BUILDING_ITEM_GENERATED_BASE+679,QLCG_ITEM_GARDEN,{"item_gardening_planter_78","石种床",&item_meshes[679],{1.28,0.24,1.3},{-0.64,0,-0.65},{0.64,0.24,0.65},item_sites_679,1,item_extension_13872_d,1,"temple_1001","temple_1001_yard_1_herb_beds",QLCG_BUILDING_ITEM,&item_gardening_temple_1001_collision,12,0,qlcg_building_material_pool+154390,2,35},5682220,34,96,0,0,0}
