/* 自动生成的公共建筑物品 */
static const float item_gardening_flag_2001_collision_scalars[]={
    1.25,0.75,0.25,0,-0.25,-0.75,-1.25,1,0.5,0.35,
};
static const uint8_t item_gardening_flag_2001_collision_boxes[][7]={
    {0,1,2,2,3,2,0},{0,2,2,2,3,2,0},{0,4,2,2,3,2,0},{0,5,2,2,3,2,0},{4,5,0,2,3,2,0},
    {6,2,2,1,3,2,0},{3,3,7,8,2,9,0},{3,1,7,2,3,2,0},
};
static const uint8_t item_gardening_flag_2001_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_gardening_flag_2001_collision={item_gardening_flag_2001_collision_scalars,item_gardening_flag_2001_collision_boxes,item_gardening_flag_2001_collision_indices,0};
static const QlcgBuildingDraw item_extension_194_d[]={{0,36,0}};
static const QlcgBuildingSocket item_sites_366[]={{"socket_plant_yao_804bf011575bd5ab",{-0.57,0.25,0},{0,0,0,1},NULL,0.44},{"socket_plant_yao_fcf3f6c191fd2f60",{0.55,0.25,0},{0,0,0,1},NULL,0.44}};
#define ITEM_ROW_item_gardening_planter_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+366,QLCG_ITEM_GARDEN,{"item_gardening_planter_4","种植槽",&item_meshes[366],{2.45,0.2,1.12},{-1.225,0,-0.56},{1.225,0.2,0.56},item_sites_366,2,item_extension_194_d,1,"flag_2001","flag_2001_yard_1_garden",QLCG_BUILDING_ITEM,&item_gardening_flag_2001_collision,8,0,qlcg_building_material_pool+3,1,1},4516108,24,36,0,0,0}
