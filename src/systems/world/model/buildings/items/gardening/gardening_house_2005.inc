/* 自动生成的公共建筑物品 */
static const float item_gardening_house_2005_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_gardening_house_2005_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_gardening_house_2005_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_gardening_house_2005_collision={item_gardening_house_2005_collision_scalars,item_gardening_house_2005_collision_boxes,item_gardening_house_2005_collision_indices,0};
static const QlcgBuildingDraw item_extension_2655_d[]={{0,288,0}};
static const QlcgBuildingSocket item_sites_663[]={{"socket_plant_hua_01470ebfb1e14aa7",{0,0.296,0},{0,0,0,1},NULL,0.57},{"socket_plant_hua_8edda4b76057014c",{0,0.296,0},{0,0,0,1},NULL,0.58},{"socket_plant_yao_0de994c09c7dbba6",{0,0.296,0},{0,0,0,1},NULL,0.35}};
#define ITEM_ROW_item_gardening_claypot_24 {QLCG_BUILDING_ITEM_GENERATED_BASE+663,QLCG_ITEM_GARDEN,{"item_gardening_claypot_24","釉陶盆",&item_meshes[663],{0.44,0.34,0.44},{-0.22,0,-0.22},{0.22,0.34,0.22},item_sites_663,3,item_extension_2655_d,1,"house_2005","house_2005_room_1_main_HenanGlazedCeramic",QLCG_BUILDING_ITEM,&item_gardening_house_2005_collision,3,0,qlcg_building_material_pool+27010,2,1},5644066,68,288,0,0,0}
