/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_4002_collision_scalars[]={
    0.75,0.25,0,-0.25,0.5,
};
static const uint8_t item_workbenches_house_4002_collision_boxes[][7]={
    {0,1,1,1,2,0,0},{0,3,1,1,2,0,0},{3,2,0,4,2,0,0},
};
static const uint8_t item_workbenches_house_4002_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_workbenches_house_4002_collision={item_workbenches_house_4002_collision_scalars,item_workbenches_house_4002_collision_boxes,item_workbenches_house_4002_collision_indices,0};
static const QlcgBuildingSocket item_extension_6054_s[]={{"socket_work_01",{0,0,-0.76},{0,0,0,1},NULL,0},{"socket_work_target_01",{0,0.795,-0.1914},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6054_d[]={{0,108,0}};
#define ITEM_ROW_item_workbenches_craft_counter_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+225,QLCG_ITEM_WORKBENCH,{"item_workbenches_craft_counter_1","工具台",&item_meshes[225],{1.44,0.79,0.58},{-0.72,0,-0.29},{0.72,0.795,0.29},item_extension_6054_s,2,item_extension_6054_d,1,"house_4002","house_4002_yard_1_woodrack_craft_counter",QLCG_BUILDING_ITEM,&item_workbenches_house_4002_collision,3,0,qlcg_building_material_pool+20,1,1},2602084,72,108,0,0,0}
