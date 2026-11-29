/* 自动生成的公共建筑物品 */
static const float item_workbenches_flag_0001_collision_scalars[]={
    -1.25,0,0.25,0.5,0.75,1,-0.25,1.25,-0.75,
};
static const uint8_t item_workbenches_flag_0001_collision_boxes[][7]={
    {0,1,2,3,1,4,0},{5,6,3,2,1,4,0},{4,2,2,2,1,4,0},{7,2,2,2,1,5,0},{7,8,2,2,3,4,0},
    {6,8,7,2,3,4,0},{6,2,4,4,3,4,0},{7,4,2,2,3,4,0},{0,4,2,2,3,4,0},{4,4,2,2,3,4,0},
};
static const uint8_t item_workbenches_flag_0001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_workbenches_flag_0001_collision={item_workbenches_flag_0001_collision_scalars,item_workbenches_flag_0001_collision_boxes,item_workbenches_flag_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_42_s[]={{"socket_work_01",{-1.779078,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_work_target_01",{-1.249078,0.706746,0},{0,0.707107,0,0.707107},NULL,0}};
static const QlcgBuildingDraw item_extension_42_d[]={{0,612,0}};
#define ITEM_ROW_item_workbenches_workbench_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+0,QLCG_ITEM_WORKBENCH,{"item_workbenches_workbench_1","工作台",&item_meshes[0],{2.8,0.88,1.02},{-1.399078,0,-0.508},{1.399078,0.87855,0.508},item_extension_42_s,2,item_extension_42_d,1,"flag_0001","flag_0001_yard_1_workbench_flag_0001_yard_1_workbench",QLCG_BUILDING_ITEM,&item_workbenches_flag_0001_collision,10,0,qlcg_building_material_pool+276,1,1},4,300,612,0,0,0}
