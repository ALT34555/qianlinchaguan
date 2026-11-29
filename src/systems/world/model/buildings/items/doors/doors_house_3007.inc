/* 自动生成的公共建筑物品 */
static const float item_doors_house_3007_collision_scalars[]={
    0.75,0.25,0,2,-0.25,0.5,1,1.75,
};
static const uint8_t item_doors_house_3007_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,7,3,0},
};
static const uint8_t item_doors_house_3007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_house_3007_collision={item_doors_house_3007_collision_scalars,item_doors_house_3007_collision_boxes,item_doors_house_3007_collision_indices,0};
static const QlcgBuildingSocket item_extension_5666_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_5666_d[]={{0,720,0}};
#define ITEM_ROW_item_doors_door_98 {QLCG_BUILDING_ITEM_GENERATED_BASE+217,QLCG_ITEM_DOOR,{"item_doors_door_98","晶片穹窗门",&item_meshes[217],{1.54,2.06,0.21},{-0.77025,0,-0.103},{0.77025,2.06,0.103},item_extension_5666_s,1,item_extension_5666_d,1,"house_3007","house_3007_door_1_arch_glass",QLCG_BUILDING_ITEM,&item_doors_house_3007_collision,4,0,qlcg_building_material_pool+252133,5,1},2493064,438,720,1.54,2.06,0}
