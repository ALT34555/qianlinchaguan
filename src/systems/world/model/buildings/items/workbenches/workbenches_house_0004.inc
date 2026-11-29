/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_0004_collision_scalars[]={
    -1.25,-0.25,0.25,0.75,0,1.25,-0.75,1.75,0.5,1.5,1.35,-1.75,
    -0.5,1,0.85,
};
static const uint8_t item_workbenches_house_0004_collision_boxes[][7]={
    {0,1,2,3,4,5,0},{0,0,2,2,4,5,0},{5,6,2,2,4,5,0},{5,0,2,2,4,5,0},{5,2,2,2,4,5,0},
    {5,1,2,2,4,7,0},{6,1,2,3,8,5,0},{4,6,8,2,8,9,0},{3,6,2,2,8,5,0},{2,2,3,2,8,5,0},
    {7,2,2,2,5,10,0},{7,1,2,2,5,10,0},{7,6,2,2,5,10,0},{7,0,2,2,5,10,0},{11,12,2,13,5,10,0},
    {4,0,13,2,5,10,0},{4,1,8,2,8,5,0},{3,1,2,2,8,7,0},{3,5,2,2,3,14,0},{3,3,2,2,4,3,0},
    {6,3,2,2,4,3,0},{1,5,3,2,3,14,0},{4,3,8,2,3,14,0},
};
static const uint8_t item_workbenches_house_0004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,
};
static const QlcgBuildingColliderPool item_workbenches_house_0004_collision={item_workbenches_house_0004_collision_scalars,item_workbenches_house_0004_collision_boxes,item_workbenches_house_0004_collision_indices,0};
static const QlcgBuildingSocket item_extension_406_s[]={{"socket_fishing_bench",{0,0.3,-0.4125},{0,0,0,1},NULL,0},{"socket_work_01",{0,0,-1.8325},{0,0,0,1},NULL,0},{"socket_work_target_01",{0,1.32,-0.9625},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_406_d[]={{0,1368,0}};
#define ITEM_ROW_item_workbenches_fishing_bench_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+20,QLCG_ITEM_WORKBENCH,{"item_workbenches_fishing_bench_1","渔具工作台",&item_meshes[20],{3.2,1.64,2.22},{-1.6,0,-1.1125},{1.6,1.64,1.1125},item_extension_406_s,3,item_extension_406_d,1,"house_0004","house_0004_yard_1_fishing_bench",QLCG_BUILDING_ITEM,&item_workbenches_house_0004_collision,23,0,qlcg_building_material_pool+251741,11,1},259492,554,1368,0,0,0}
