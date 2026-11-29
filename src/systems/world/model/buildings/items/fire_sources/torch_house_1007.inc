/* 自动生成的公共建筑物品 */
static const float item_torch_house_1007_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,0.125,-0.75,
};
static const uint8_t item_torch_house_1007_collision_boxes[][7]={
    {0,1,0,0,2,3,0},{3,0,3,0,2,3,0},{0,4,0,0,2,3,0},{1,4,0,0,2,5,0},{0,6,0,0,2,3,0},
    {4,0,0,1,2,3,0},{6,4,0,0,2,5,0},{6,0,0,0,2,3,0},
};
static const uint8_t item_torch_house_1007_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_torch_house_1007_collision={item_torch_house_1007_collision_scalars,item_torch_house_1007_collision_boxes,item_torch_house_1007_collision_indices,0};
static const QlcgBuildingSocket item_extension_1850_s[]={{"socket_fire",{0,0.47,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1850_d[]={{0,408,0}};
#define ITEM_ROW_item_fire_sources_brazier_22 {QLCG_BUILDING_ITEM_GENERATED_BASE+541,QLCG_ITEM_FIRE,{"item_fire_sources_brazier_22","露炭铜炉",&item_meshes[541],{1.16,0.48,1.22},{-0.58,0,-0.61},{0.58,0.48,0.61},item_extension_1850_s,1,item_extension_1850_d,1,"house_1007","house_1007_yard_1_fire_circle",QLCG_BUILDING_ITEM,&item_torch_house_1007_collision,8,0,qlcg_building_material_pool+253176,3,1},5139466,112,408,0,0,0,.subtype=QLCG_ITEM_TORCH}
