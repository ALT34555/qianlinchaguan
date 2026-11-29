/* 自动生成的公共建筑物品 */
static const float item_gardening_flag_3001_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_gardening_flag_3001_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},{0,0,0,0,1,3,0},{2,0,0,0,1,3,0},
    {2,2,0,0,1,0,0},
};
static const uint8_t item_gardening_flag_3001_collision_indices[]={
    0,1,2,3,4,1,5,
};
static const QlcgBuildingColliderPool item_gardening_flag_3001_collision={item_gardening_flag_3001_collision_scalars,item_gardening_flag_3001_collision_boxes,item_gardening_flag_3001_collision_indices,0};
static const QlcgBuildingDraw item_extension_3764_d[]={{0,192,0}};
static const QlcgBuildingSocket item_sites_171[]={{"socket_plant_hua_96fd273ef8470b73",{0,0.334,0},{0,0,0,1},NULL,0.36},{"socket_plant_hua_865ba354f55c3d82",{0,0.334,0},{0,0,0,1},NULL,0.48}};
static const QlcgBuildingDraw item_extension_238_d[]={{0,240,0}};
static const QlcgBuildingSocket item_sites_662[]={{"socket_plant_hua_7d317fe008354336",{0,0.2935,0.00675},{0,0,0,1},NULL,0.31}};
#define ITEM_ROW_item_gardening_planter_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+171,QLCG_ITEM_GARDEN,{"item_gardening_planter_2","种植槽",&item_meshes[171],{0.54,0.33,0.54},{-0.27,0,-0.27},{0.27,0.334,0.27},item_sites_171,2,item_extension_3764_d,1,"house_3002","house_3002_room_1_study_glazed_planter",QLCG_BUILDING_ITEM,&item_gardening_flag_3001_collision,3,0,qlcg_building_material_pool+2266,2,1},1893640,68,192,0,0,0}
#define ITEM_ROW_item_gardening_planter_67 {QLCG_BUILDING_ITEM_GENERATED_BASE+662,QLCG_ITEM_GARDEN,{"item_gardening_planter_67","悬挂竹花箱",&item_meshes[662],{0.44,0.58,0.26},{-0.22,0,-0.12775},{0.22,0.585,0.12775},item_sites_662,1,item_extension_238_d,1,"flag_3001","flag_3001_room_1_right",QLCG_BUILDING_ITEM,&item_gardening_flag_3001_collision,4,0,qlcg_building_material_pool+272,2,4},5642482,92,240,0,0,0}
