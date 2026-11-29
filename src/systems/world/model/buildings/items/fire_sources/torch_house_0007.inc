/* 自动生成的公共建筑物品 */
static const float item_torch_house_0007_collision_scalars[]={
    0.5,0.25,0,-0.25,0.75,-0.75,
};
static const uint8_t item_torch_house_0007_collision_boxes[][7]={
    {0,1,0,1,2,1,0},{0,3,0,1,2,1,0},{1,4,1,1,2,1,0},{3,4,1,1,2,1,0},{3,1,1,1,2,1,0},
    {5,1,1,1,2,1,0},{3,3,1,1,2,1,0},{5,3,1,1,2,1,0},{1,5,4,1,2,1,0},{5,5,1,1,2,1,0},
};
static const uint8_t item_torch_house_0007_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_torch_house_0007_collision={item_torch_house_0007_collision_scalars,item_torch_house_0007_collision_boxes,item_torch_house_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_492_s[]={{"socket_fire",{-0.027281,0.208504,-0.039544},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_492_d[]={{0,624,0}};
#define ITEM_ROW_item_fire_sources_campfire_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+533,QLCG_ITEM_FIRE,{"item_fire_sources_campfire_8","毛石围火",&item_meshes[533],{1.6,0.27,1.7},{-0.800763,0,-0.851625},{0.800763,0.272208,0.851625},item_extension_492_s,1,item_extension_492_d,1,"house_0007","house_0007_yard_1_fire_circle",QLCG_BUILDING_ITEM,&item_torch_house_0007_collision,10,0,qlcg_building_material_pool+215528,1,1},5084686,534,624,0,0,0,.subtype=QLCG_ITEM_TORCH}
