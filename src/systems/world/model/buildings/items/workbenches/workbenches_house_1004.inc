/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_1004_collision_scalars[]={
    0.25,0.75,0,1.5,-0.25,-0.75,-1.25,0.5,-0.5,1.25,
};
static const uint8_t item_workbenches_house_1004_collision_boxes[][7]={
    {0,1,0,0,2,3,0},{0,0,0,0,2,3,0},{0,4,0,0,2,3,0},{0,5,0,0,2,3,0},{6,5,0,0,2,7,0},
    {6,2,0,7,2,3,0},{6,1,0,0,2,7,0},{8,5,7,0,2,3,0},{8,2,7,7,7,3,0},{8,1,7,0,2,3,0},
    {9,0,0,0,2,7,0},{9,4,0,0,2,7,0},{1,2,0,7,2,7,0},
};
static const uint8_t item_workbenches_house_1004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,
};
static const QlcgBuildingColliderPool item_workbenches_house_1004_collision={item_workbenches_house_1004_collision_scalars,item_workbenches_house_1004_collision_boxes,item_workbenches_house_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_1116_s[]={{"socket_fire",{-0.3625,0.7,0.6075},{0,0,0,1},NULL,0},{"socket_work_01",{-0.3625,0,1.2325},{0,1,0,0},NULL,0},{"socket_work_target_01",{-0.3625,0.7,0.7375},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_1116_d[]={{0,480,0}};
#define ITEM_ROW_item_workbenches_forge_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+795,QLCG_ITEM_WORKBENCH,{"item_workbenches_forge_1","锻炉",&item_meshes[795],{2.33,1.38,1.53},{-1.1625,0,-0.7625},{1.1625,1.375,0.7625},item_extension_1116_s,3,item_extension_1116_d,1,"house_1004","house_1004_yard_1_forge_prop_furnace",QLCG_BUILDING_ITEM,&item_workbenches_house_1004_collision,13,0,qlcg_building_material_pool+210394,5,1},6242278,220,480,0,0,0}
