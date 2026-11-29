/* 自动生成的公共建筑物品 */
static const float item_doors_house_3006_collision_scalars[]={
    0,0.25,1,2,-0.25,0.5,1.75,
};
static const uint8_t item_doors_house_3006_collision_boxes[][7]={
    {0,1,2,1,0,3,0},{0,4,2,1,0,3,0},{0,0,2,5,6,3,0},
};
static const uint8_t item_doors_house_3006_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_doors_house_3006_collision={item_doors_house_3006_collision_scalars,item_doors_house_3006_collision_boxes,item_doors_house_3006_collision_indices,0};
static const QlcgBuildingSocket item_extension_5128_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_5128_d[]={{0,2232,0}};
#define ITEM_ROW_item_doors_door_96 {QLCG_BUILDING_ITEM_GENERATED_BASE+214,QLCG_ITEM_DOOR,{"item_doors_door_96","青釉百叶门",&item_meshes[214],{1.53,2.06,0.16},{-0.7645,0,-0.079462},{0.7645,2.062,0.079462},item_extension_5128_s,1,item_extension_5128_d,1,"house_3006","house_3006_door_1_jade_shutters",QLCG_BUILDING_ITEM,&item_doors_house_3006_collision,3,0,qlcg_building_material_pool+252492,8,1},2463376,948,2232,1.53,2.06,0}
