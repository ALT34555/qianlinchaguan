/* 自动生成的公共建筑物品 */
static const float item_workbenches_tent_1001_collision_scalars[]={
    1.25,0.25,0,-0.25,-0.75,1,-1.25,0.75,0.5,1.5,
};
static const uint8_t item_workbenches_tent_1001_collision_boxes[][7]={
    {0,1,1,1,2,0,0},{0,3,1,1,2,0,0},{0,4,1,1,5,0,0},{3,4,0,1,5,0,0},{6,1,1,7,7,0,0},
    {4,3,1,1,2,0,0},{3,3,1,1,8,0,0},{1,3,1,1,1,9,0},{7,3,1,1,1,0,0},{4,1,1,1,2,9,0},
    {3,1,1,1,2,0,0},{1,1,1,1,1,0,0},{7,1,1,1,2,0,0},{4,7,1,1,7,0,0},{0,7,1,1,7,0,0},
};
static const uint8_t item_workbenches_tent_1001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,
};
static const QlcgBuildingColliderPool item_workbenches_tent_1001_collision={item_workbenches_tent_1001_collision_scalars,item_workbenches_tent_1001_collision_boxes,item_workbenches_tent_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_14160_s[]={{"socket_workbench",{0.10312,0.28,-0.00275},{0,0,0,1},NULL,0},{"socket_work_01",{0.10312,0,0.79225},{0,1,0,0},NULL,0},{"socket_work_target_01",{0.10312,1.25,0.34725},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_14160_d[]={{0,828,0},{828,336,2}};
#define ITEM_ROW_item_workbenches_workbench_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+338,QLCG_ITEM_WORKBENCH,{"item_workbenches_workbench_10","工作台",&item_meshes[338],{2.61,1.42,1.01},{-1.30312,0,-0.50275},{1.30312,1.418356,0.50275},item_extension_14160_s,3,item_extension_14160_d,2,"tent_1001","tent_1001_yard_1_workbench_tent_1001_yard_1_workbench",QLCG_BUILDING_ITEM,&item_workbenches_tent_1001_collision,15,0,qlcg_building_material_pool+250638,14,1},4357756,598,1164,0,0,0}
