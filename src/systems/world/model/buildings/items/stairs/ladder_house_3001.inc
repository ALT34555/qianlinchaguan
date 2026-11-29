/* 自动生成的公共建筑物品 */
static const float item_ladder_house_3001_collision_scalars[]={
    0,-0.25,0.5,0.25,1.25,2.75,-0.75,2.5,1.5,0.75,0.125,1.75,
};
static const uint8_t item_ladder_house_3001_collision_boxes[][7]={
    {0,1,2,3,4,5,0},{0,6,2,3,7,5,0},{0,3,2,3,0,8,0},{0,9,2,3,0,10,0},{0,1,2,3,11,5,0},
    {0,1,2,3,4,7,0},{0,3,2,3,0,4,0},{0,1,2,3,11,7,0},
};
static const uint8_t item_ladder_house_3001_collision_indices[]={
    0,1,2,3,1,4,5,6,7,
};
static const QlcgBuildingColliderPool item_ladder_house_3001_collision={item_ladder_house_3001_collision_scalars,item_ladder_house_3001_collision_boxes,item_ladder_house_3001_collision_indices,0};
static const QlcgBuildingDraw item_extension_3690_d[]={{0,324,0}};
#define ITEM_ROW_item_stairs_ladder_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+1276,QLCG_ITEM_STAIRS,{"item_stairs_ladder_2","木斜梯",&item_meshes[1273],{0.91,2.7,1.06},{-0.4575,0,-0.529038},{0.4575,2.700172,0.529038},NULL,0,item_extension_3690_d,1,"house_3001","house_3001_room_3_tower_storey_ladder_1",QLCG_BUILDING_ITEM,&item_ladder_house_3001_collision,6,0,qlcg_building_material_pool+153,1,1},9349126,216,324,0,0,0,.subtype=QLCG_ITEM_LADDER}
#define ITEM_ROW_item_stairs_ladder_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+1277,QLCG_ITEM_STAIRS,{"item_stairs_ladder_3","木斜梯",&item_meshes[1274],{0.91,2.47,1},{-0.4575,0,-0.498877},{0.4575,2.471065,0.498877},NULL,0,item_extension_3690_d,1,"house_3001","house_3001_room_3_tower_storey_ladder_2",QLCG_BUILDING_ITEM,&item_ladder_house_3001_collision,3,0,qlcg_building_material_pool+153,1,7},9352366,216,324,0,0,0,.subtype=QLCG_ITEM_LADDER}
