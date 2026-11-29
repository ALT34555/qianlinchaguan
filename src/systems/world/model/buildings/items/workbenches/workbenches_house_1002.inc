/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_1002_collision_scalars[]={
    0.75,0.25,0,1,-0.25,0.5,
};
static const uint8_t item_workbenches_house_1002_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},
};
static const uint8_t item_workbenches_house_1002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_workbenches_house_1002_collision={item_workbenches_house_1002_collision_scalars,item_workbenches_house_1002_collision_boxes,item_workbenches_house_1002_collision_indices,0};
static const QlcgBuildingSocket item_extension_719_s[]={{"socket_fire",{0,0.25,0.12},{0,0,0,1},NULL,0},{"socket_work_01",{0,0,0.745},{0,1,0,0},NULL,0},{"socket_work_target_01",{0,0.25,0.425},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_719_d[]={{0,348,0}};
#define ITEM_ROW_item_workbenches_kiln_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+741,QLCG_ITEM_WORKBENCH,{"item_workbenches_kiln_1","窑炉",&item_meshes[741],{1.28,0.92,0.96},{-0.64,0,-0.48},{0.64,0.9185,0.48},item_extension_719_s,3,item_extension_719_d,1,"house_1002","house_1002_room_1_pottery_masonry_hearth",QLCG_BUILDING_ITEM,&item_workbenches_house_1002_collision,3,0,qlcg_building_material_pool+253074,4,1},6101014,194,348,0,0,0}
