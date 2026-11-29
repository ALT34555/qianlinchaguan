/* 自动生成的公共建筑物品 */
static const float item_gardening_house_0007_collision_scalars[]={
    0.25,0,-0.25,
};
static const uint8_t item_gardening_house_0007_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,0,0,0,1,0,0},{2,2,0,0,1,0,0},
};
static const uint8_t item_gardening_house_0007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_gardening_house_0007_collision={item_gardening_house_0007_collision_scalars,item_gardening_house_0007_collision_boxes,item_gardening_house_0007_collision_indices,0};
static const QlcgBuildingDraw item_extension_440_d[]={{0,456,0}};
static const QlcgBuildingSocket item_sites_529[]={{"socket_plant_cao_8e087720e131b17b",{0,0.06,0},{0,0,0,1},NULL,0.43},{"socket_plant_cao_7abe3d1ed038e5f7",{0,0.06,0},{0,0,0,1},NULL,0.56},{"socket_plant_yao_2f2361153d25776e",{0,0.06,0},{0,0,0,1},NULL,0.46}};
#define ITEM_ROW_item_gardening_planter_64 {QLCG_BUILDING_ITEM_GENERATED_BASE+529,QLCG_ITEM_GARDEN,{"item_gardening_planter_64","碎石种床",&item_meshes[529],{0.78,0.13,0.74},{-0.390585,0,-0.3698},{0.390585,0.128299,0.3698},item_sites_529,3,item_extension_440_d,1,"house_0007","house_0007_room_1_velvet_rest",QLCG_BUILDING_ITEM,&item_gardening_house_0007_collision,4,0,qlcg_building_material_pool+145849,1,1},5077006,394,456,0,0,0}
