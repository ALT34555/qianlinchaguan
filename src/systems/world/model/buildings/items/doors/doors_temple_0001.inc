/* 自动生成的公共建筑物品 */
static const float item_doors_temple_0001_collision_scalars[]={
    0.25,0,1.75,-0.25,0.5,1.85,
};
static const uint8_t item_doors_temple_0001_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,4,1,2,0},{1,1,4,4,2,5,0},
};
static const uint8_t item_doors_temple_0001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_temple_0001_collision={item_doors_temple_0001_collision_scalars,item_doors_temple_0001_collision_boxes,item_doors_temple_0001_collision_indices,0};
static const QlcgBuildingSocket item_extension_13698_s[]={{"socket_rabbit_hole",{0,0,-0.02415},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_13698_d[]={{0,216,2}};
#define ITEM_ROW_item_doors_door_69 {QLCG_BUILDING_ITEM_GENERATED_BASE+610,QLCG_ITEM_DOOR,{"item_doors_door_69","门扇",&item_meshes[610],{0.82,1.75,0.12},{-0.4125,0,-0.05985},{0.4125,1.75,0.05985},item_extension_13698_s,1,item_extension_13698_d,1,"temple_0001","temple_0001_room_1_cleft_sealed_room_door_leaf",QLCG_BUILDING_ITEM,&item_doors_temple_0001_collision,4,0,qlcg_building_material_pool+9258,1,1},5568862,144,216,0.82,1.75,0}
