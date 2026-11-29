/* 自动生成的公共建筑物品 */
static const float item_doors_temple_1003_collision_scalars[]={
    0.25,0,1.75,-0.25,0.5,1.85,
};
static const uint8_t item_doors_temple_1003_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{1,1,4,4,2,5,0},
};
static const uint8_t item_doors_temple_1003_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_temple_1003_collision={item_doors_temple_1003_collision_scalars,item_doors_temple_1003_collision_boxes,item_doors_temple_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_13907_s[]={{"socket_rabbit_hole",{0,0,-0.02415},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13907_d[]={{0,216,2}};
#define ITEM_ROW_item_doors_door_70 {QLCG_BUILDING_ITEM_GENERATED_BASE+611,QLCG_ITEM_DOOR,{"item_doors_door_70","门扇",&item_meshes[611],{0.74,1.75,0.12},{-0.37105,0,-0.05985},{0.37105,1.75,0.05985},item_extension_13907_s,1,item_extension_13907_d,1,"temple_1003","temple_1003_room_1_open_rotunda_sealed_room_door_leaf",QLCG_BUILDING_ITEM,&item_doors_temple_1003_collision,4,0,qlcg_building_material_pool+9258,1,1},5571022,144,216,0.74,1.75,0}
