/* 自动生成的公共建筑物品 */
static const float item_workbenches_house_3001_collision_scalars[]={
    0.75,0.25,0,1,-0.25,-0.75,0.5,2.75,2.5,
};
static const uint8_t item_workbenches_house_3001_collision_boxes[][7]={
    {0,0,1,1,2,3,0},{0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,1,1,0,2,3,0},{2,4,6,1,2,7,0},
    {2,6,6,6,2,3,0},{2,4,6,1,8,7,0},{1,5,1,1,8,7,0},{4,5,1,1,8,7,0},
};
static const uint8_t item_workbenches_house_3001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,
};
static const QlcgBuildingColliderPool item_workbenches_house_3001_collision={item_workbenches_house_3001_collision_scalars,item_workbenches_house_3001_collision_boxes,item_workbenches_house_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_3745_s[]={{"socket_fire",{0,0.25,0.175},{0,0,0,1},NULL,0},{"socket_work_01",{0,0,1.225},{0,1,0,0},NULL,0},{"socket_work_target_01",{0,0.25,0.48},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_3745_d[]={{0,420,0}};
#define ITEM_ROW_item_workbenches_dye_hearth_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+907,QLCG_ITEM_WORKBENCH,{"item_workbenches_dye_hearth_1","染坊炉灶",&item_meshes[906],{1.28,2.81,1.07},{-0.64,0,-0.535},{0.64,2.81,0.535},item_extension_3745_s,3,item_extension_3745_d,1,"house_3001","house_3001_yard_2_dyeworks_masonry_hearth",QLCG_BUILDING_ITEM,&item_workbenches_house_3001_collision,9,0,qlcg_building_material_pool+105108,7,1},6566650,242,420,0,0,0}
