/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_3003_collision_scalars[]={
    1.25,0.25,0,1.5,0.75,1.75,-0.25,-0.75,-1.25,1,-1,0.5,
    1.85,2.5,2.75,
};
static const uint8_t item_workbenches_house_3003_collision_boxes[][7]={
    {0,0,1,1,2,3,0},{0,4,1,1,2,5,0},{0,1,1,1,2,5,0},{0,6,1,1,2,5,0},{0,7,1,1,2,5,0},
    {0,8,1,1,2,5,0},{6,8,0,1,2,5,0},{8,2,1,9,2,5,0},{10,0,11,1,2,3,0},{2,6,9,4,1,3,0},
    {2,4,9,1,1,5,0},{2,0,11,1,2,1,0},{4,0,1,1,2,3,0},{2,8,3,1,5,12,0},{8,2,1,9,5,12,0},
    {2,7,9,1,5,13,0},{7,1,1,4,5,13,0},{2,2,11,11,5,14,0},{1,4,4,1,5,13,0},{4,2,1,11,5,13,0},
    {0,2,1,9,5,12,0},
};
static const uint8_t item_workbenches_house_3003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,
};
static const QlcgBuildingColliderPool item_workbenches_house_3003_collision={item_workbenches_house_3003_collision_scalars,item_workbenches_house_3003_collision_boxes,item_workbenches_house_3003_collision_indices,0};
static const QlcgBuildingSocket item_extension_4230_s[]={{"socket_fire",{0,0.39,0.6035},{0,0,0,1},NULL,0},{"socket_work_01",{0,0,1.7535},{0,1,0,0},NULL,0},{"socket_work_target_01",{0,0.39,1.0085},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_4230_d[]={{0,492,0}};
#define ITEM_ROW_item_workbenches_kiln_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+917,QLCG_ITEM_WORKBENCH,{"item_workbenches_kiln_2","窑炉",&item_meshes[916],{2.36,2.81,2.21},{-1.18,0,-1.1065},{1.18,2.805,1.1065},item_extension_4230_s,3,item_extension_4230_d,1,"house_3003","house_3003_yard_2_clayworks_mudbrick_pottery_kiln",QLCG_BUILDING_ITEM,&item_workbenches_house_3003_collision,21,0,qlcg_building_material_pool+145848,2,1},6612262,264,492,0,0,0}
