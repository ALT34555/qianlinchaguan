/* 自动生成的公共建筑物品 */
static const float item_stairs_temple_1001_collision_scalars[]={
    0.75,0.25,0,-0.25,0.5,-0.75,1,1.25,
};
static const uint8_t item_stairs_temple_1001_collision_boxes[][7]={
    {0,0,1,1,2,1,0},{3,0,0,1,2,1,0},{0,1,1,1,2,4,0},{3,1,0,1,2,4,0},{0,3,1,1,1,0,0},
    {3,3,0,1,1,0,0},{0,5,1,1,4,6,0},{3,5,0,1,4,6,0},{7,0,1,1,2,1,0},{7,1,1,1,2,4,0},
    {3,1,7,1,2,4,0},{3,0,7,1,2,1,0},{7,3,1,1,2,0,0},{3,3,7,1,2,0,0},{7,5,1,1,2,0,0},
    {3,5,7,1,2,0,0},{0,1,1,1,2,1,0},{0,3,1,1,2,1,0},{3,2,0,4,2,1,0},
};
static const uint8_t item_stairs_temple_1001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,
};
static const QlcgBuildingColliderPool item_stairs_temple_1001_collision={item_stairs_temple_1001_collision_scalars,item_stairs_temple_1001_collision_boxes,item_stairs_temple_1001_collision_indices,0};
static const QlcgBuildingDraw item_extension_13819_d[]={{0,432,2}};
static const QlcgBuildingDraw item_extension_13826_d[]={{0,360,2}};
static const QlcgBuildingDraw item_extension_13834_d[]={{0,144,2}};
#define ITEM_ROW_item_stairs_stone_steps_19 {QLCG_BUILDING_ITEM_GENERATED_BASE+1297,QLCG_ITEM_STAIRS,{"item_stairs_stone_steps_19","青石登坛阶",&item_meshes[1294],{1.73,0.93,1.85},{-0.8625,0,-0.9249},{0.8625,0.928,0.9249},NULL,0,item_extension_13819_d,1,"temple_1001","temple_1001_room_1_round_terraces",QLCG_BUILDING_ITEM,&item_stairs_temple_1001_collision,8,0,qlcg_building_material_pool+252785,6,1},9420118,288,432,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
#define ITEM_ROW_item_stairs_stone_steps_20 {QLCG_BUILDING_ITEM_GENERATED_BASE+1298,QLCG_ITEM_STAIRS,{"item_stairs_stone_steps_20","青石登坛阶",&item_meshes[1295],{2.69,0.68,1.7},{-1.3475,0,-0.8505},{1.3475,0.678,0.8505},NULL,0,item_extension_13826_d,1,"temple_1001","temple_1001_room_1_tiled_hall",QLCG_BUILDING_ITEM,&item_stairs_temple_1001_collision,8,0,qlcg_building_material_pool+252779,6,9},9424438,240,360,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
#define ITEM_ROW_item_stairs_stone_steps_21 {QLCG_BUILDING_ITEM_GENERATED_BASE+1299,QLCG_ITEM_STAIRS,{"item_stairs_stone_steps_21","青石登坛阶",&item_meshes[1296],{1.89,0.24,0.71},{-0.9475,0,-0.3555},{0.9475,0.238,0.3555},NULL,0,item_extension_13834_d,1,"temple_1001","temple_1001_room_1_twin_pavilions",QLCG_BUILDING_ITEM,&item_stairs_temple_1001_collision,3,0,qlcg_building_material_pool+61163,2,17},9428038,96,144,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
