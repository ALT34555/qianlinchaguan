/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_3005_collision_scalars[]={
    1.25,0.25,0,1.75,0.75,-0.25,-0.75,-1.25,1,1.5,1.85,2.25,
    -0.5,0.5,2.75,2,
};
static const uint8_t item_workbenches_house_3005_collision_boxes[][7]={
    {0,0,1,1,2,3,0},{0,4,1,1,2,3,0},{0,1,1,1,2,3,0},{0,5,1,1,2,3,0},{0,6,1,1,2,3,0},
    {0,7,1,1,2,3,0},{5,7,0,1,2,3,0},{7,1,1,0,2,3,0},{2,2,8,8,1,9,0},{2,0,8,1,2,3,0},
    {2,7,9,1,3,10,0},{7,1,1,0,3,10,0},{6,5,1,4,3,11,0},{2,12,13,13,3,14,0},{4,5,1,4,3,11,0},
    {2,1,13,1,3,11,0},{2,4,8,1,3,15,0},{1,0,0,1,3,10,0},{0,2,1,8,3,10,0},
};
static const uint8_t item_workbenches_house_3005_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,
};
static const QlcgBuildingColliderPool item_workbenches_house_3005_collision={item_workbenches_house_3005_collision_scalars,item_workbenches_house_3005_collision_boxes,item_workbenches_house_3005_collision_indices,0};
static const QlcgBuildingSocket item_extension_4755_s[]={{"socket_fire_left",{0,0.633,0.51},{0,0,0,1},NULL,0},{"socket_work_01",{0,0,1.835},{0,1,0,0},NULL,0},{"socket_work_target_01",{0,0.633,1.09},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_4755_d[]={{0,468,0}};
static const QlcgBuildingSocket item_extension_4756_s[]={{"socket_fire_right",{0,0.633,0.51},{0,0,0,1},NULL,0},{"socket_work_01",{0,0,1.835},{0,1,0,0},NULL,0},{"socket_work_target_01",{0,0.633,1.09},{0,1,0,0},NULL,0}};
#define ITEM_ROW_item_workbenches_kiln_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+926,QLCG_ITEM_WORKBENCH,{"item_workbenches_kiln_3","窑炉",&item_meshes[925],{2.7,2.86,2.52},{-1.35,0,-1.26},{1.35,2.86,1.26},item_extension_4755_s,3,item_extension_4755_d,1,"house_3005","house_3005_yard_2_kilnworks_brick_kiln",QLCG_BUILDING_ITEM,&item_workbenches_house_3005_collision,19,0,qlcg_building_material_pool+99699,6,1},6648418,312,468,0,0,0}
#define ITEM_ROW_item_workbenches_kiln_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+927,QLCG_ITEM_WORKBENCH,{"item_workbenches_kiln_4","窑炉",&item_meshes[925],{2.7,2.86,2.52},{-1.35,0,-1.26},{1.35,2.86,1.26},item_extension_4756_s,3,item_extension_4755_d,1,"house_3005","house_3005_yard_2_kilnworks_brick_kiln",QLCG_BUILDING_ITEM,&item_workbenches_house_3005_collision,19,0,qlcg_building_material_pool+99699,6,1},6648418,312,468,0,0,0}
