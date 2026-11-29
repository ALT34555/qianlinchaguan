/* 自动生成的公共建筑物品 */
static const float item_roofs_house_0003_collision_scalars[]={
    3.25,0,0.25,0.5,1.25,1.75,-0.75,1,-1.25,-1.75,0.75,-2.25,
    -2.75,0.125,3,2.75,2.25,-3.25,1.5,3.5,1.85,
};
static const uint8_t item_roofs_house_0003_collision_boxes[][7]={
    {0,1,2,3,4,5,0},{0,6,2,2,7,4,0},{0,8,2,2,3,7,0},{0,9,2,2,2,10,0},{0,11,2,2,1,3,0},
    {0,12,2,2,1,13,0},{1,12,14,2,1,13,0},{1,11,14,2,1,3,0},{1,9,14,2,2,10,0},{1,8,14,2,3,7,0},
    {1,6,14,2,7,4,0},{1,1,14,3,4,5,0},{0,15,2,2,1,13,0},{0,16,2,2,1,3,0},{0,5,2,2,2,10,0},
    {0,4,2,2,10,7,0},{0,10,2,2,7,4,0},{1,10,14,2,7,4,0},{1,4,14,2,3,7,0},{1,5,14,2,2,10,0},
    {1,16,14,2,1,3,0},{1,15,14,2,1,13,0},{17,1,2,3,18,5,0},{1,1,19,3,5,20,0},
};
static const uint8_t item_roofs_house_0003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
};
static const QlcgBuildingColliderPool item_roofs_house_0003_collision={item_roofs_house_0003_collision_scalars,item_roofs_house_0003_collision_boxes,item_roofs_house_0003_collision_indices,0};
static const QlcgBuildingDraw item_extension_374_d[]={{0,108,0}};
#define ITEM_ROW_item_roofs_roof_140 {QLCG_BUILDING_ITEM_GENERATED_BASE+483,QLCG_ITEM_ROOF,{"item_roofs_roof_140","屋顶",&item_meshes[483],{6.1,1.78,5.09},{-3.05,0,-2.546835},{3.05,1.783115,2.546835},NULL,0,item_extension_374_d,1,"house_0003","house_0003_room_1_grain",QLCG_BUILDING_ITEM,&item_roofs_house_0003_collision,24,0,qlcg_building_material_pool+66247,2,1},4880746,72,108,6.1,0,5.09}
