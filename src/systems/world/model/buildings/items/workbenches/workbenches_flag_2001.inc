/* 自动生成的公共建筑物品 */
static const float item_workbenches_flag_2001_collision_scalars[]={
    0.75,0.25,0,-0.25,-0.75,0.5,
};
static const uint8_t item_workbenches_flag_2001_collision_boxes[][7]={
    {0,1,1,1,2,0,0},{0,3,1,1,2,0,0},{4,2,1,5,2,0,0},{2,2,5,5,5,0,0},
};
static const uint8_t item_workbenches_flag_2001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_workbenches_flag_2001_collision={item_workbenches_flag_2001_collision_scalars,item_workbenches_flag_2001_collision_boxes,item_workbenches_flag_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_156_s[]={{"socket_work_01",{-1.27,0,-0.0075},{0,0.707107,0,0.707107},NULL,0},{"socket_work_target_01",{-0.825,0.76,-0.0075},{0,0.707107,0,0.707107},NULL,0}};
static const QlcgBuildingDraw item_extension_156_d[]={{0,360,0}};
#define ITEM_ROW_item_workbenches_workbench_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+2,QLCG_ITEM_WORKBENCH,{"item_workbenches_workbench_3","工作台",&item_meshes[2],{1.95,0.85,0.68},{-0.975,0,-0.3375},{0.975,0.8495,0.3375},item_extension_156_s,2,item_extension_156_d,1,"flag_2001","flag_2001_yard_1_workbench_flag_2001_yard_1_workbench",QLCG_BUILDING_ITEM,&item_workbenches_flag_2001_collision,4,0,qlcg_building_material_pool+253221,3,1},10948,240,360,0,0,0}
