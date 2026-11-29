/* 自动生成的公共建筑物品 */
static const float item_stairs_house_3005_collision_scalars[]={
    0.25,1.75,0,0.5,-0.25,1.25,0.75,1,1.5,-0.75,2,2.25,
    1.85,-1.25,2.5,-1.75,2.75,
};
static const uint8_t item_stairs_house_3005_collision_boxes[][7]={
    {0,1,0,0,2,3,0},{4,1,0,0,2,3,0},{0,5,0,0,2,6,0},{4,5,0,0,2,6,0},{0,6,0,0,3,5,0},
    {4,6,0,0,3,5,0},{0,0,0,0,7,8,0},{4,0,0,0,7,8,0},{0,4,0,0,7,1,0},{4,4,0,0,7,1,0},
    {0,9,0,0,8,10,0},{4,9,0,0,8,10,0},{2,9,3,0,1,11,0},{2,4,3,0,1,12,0},{0,13,0,0,1,14,0},
    {4,13,0,0,1,14,0},{0,15,0,0,11,16,0},{4,15,0,0,11,16,0},{2,15,3,0,11,16,0},{2,13,3,0,10,11,0},
    {0,5,0,0,2,3,0},{4,5,0,0,2,3,0},{0,6,0,0,2,6,0},{4,6,0,0,2,6,0},{0,0,0,0,3,5,0},
    {4,0,0,0,3,5,0},{0,9,0,0,8,1,0},{4,9,0,0,8,1,0},{0,13,0,0,1,11,0},{4,13,0,0,1,11,0},
};
static const uint8_t item_stairs_house_3005_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,8,9,26,27,12,13,28,29,19,
};
static const QlcgBuildingColliderPool item_stairs_house_3005_collision={item_stairs_house_3005_collision_scalars,item_stairs_house_3005_collision_boxes,item_stairs_house_3005_collision_indices,0};
static const QlcgBuildingDraw item_extension_4739_d[]={{0,624,0}};
static const QlcgBuildingDraw item_extension_4740_d[]={{0,552,0}};
#define ITEM_ROW_item_stairs_staircase_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+1281,QLCG_ITEM_STAIRS,{"item_stairs_staircase_5","木楼梯",&item_meshes[1278],{0.87,2.73,3.96},{-0.432798,0,-1.982225},{0.432798,2.734,1.982225},NULL,0,item_extension_4739_d,1,"house_3005","house_3005_room_3_lookout_stairs_to_second",QLCG_BUILDING_ITEM,&item_stairs_house_3005_collision,20,0,qlcg_building_material_pool+147556,1,1},9368926,380,624,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
#define ITEM_ROW_item_stairs_staircase_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+1282,QLCG_ITEM_STAIRS,{"item_stairs_staircase_6","木楼梯",&item_meshes[1279],{0.87,2.33,2.99},{-0.432798,0,-1.494063},{0.432798,2.334,1.494063},NULL,0,item_extension_4740_d,1,"house_3005","house_3005_room_3_lookout_stairs_to_third",QLCG_BUILDING_ITEM,&item_stairs_house_3005_collision,15,0,qlcg_building_material_pool+72311,1,21},9374734,332,552,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
