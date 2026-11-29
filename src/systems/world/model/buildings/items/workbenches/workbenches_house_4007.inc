/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_4007_collision_scalars[]={
    -0.75,0.25,0,1,-0.25,0.75,1.25,-1.25,0.5,
};
static const uint8_t item_workbenches_house_4007_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,1,2,3,0},{5,4,1,1,2,3,0},{6,1,1,1,1,5,0},
    {6,4,1,1,1,5,0},{7,2,1,8,1,5,0},{2,2,8,8,1,3,0},
};
static const uint8_t item_workbenches_house_4007_collision_indices[]={
    0,1,2,3,4,5,6,7,
};
static const QlcgBuildingColliderPool item_workbenches_house_4007_collision={item_workbenches_house_4007_collision_scalars,item_workbenches_house_4007_collision_boxes,item_workbenches_house_4007_collision_indices,0};
static const QlcgBuildingSocket item_extension_8896_s[]={{"socket_work_01",{0,0,-0.78},{0,0,0,1},NULL,0},{"socket_work_target_01",{0,0.8415,-0.2046},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_8896_d[]={{0,264,0}};
#define ITEM_ROW_item_workbenches_track_workbench_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+276,QLCG_ITEM_WORKBENCH,{"item_workbenches_track_workbench_1","轨道工作台",&item_meshes[276],{2.05,0.94,0.62},{-1.025,0,-0.31},{1.025,0.942336,0.31},item_extension_8896_s,2,item_extension_8896_d,1,"house_4007","house_4007_yard_1_night_measure_movable_track_workbench",QLCG_BUILDING_ITEM,&item_workbenches_house_4007_collision,8,0,qlcg_building_material_pool+224355,3,1},3338536,140,264,0,0,0}
