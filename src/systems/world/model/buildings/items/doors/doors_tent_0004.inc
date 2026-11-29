/* 自动生成的公共建筑物品 */
static const float item_doors_tent_0004_collision_scalars[]={
    -0.75,-0.25,0.25,0,1.5,0.5,0.75,
};
static const uint8_t item_doors_tent_0004_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{3,2,5,2,3,4,0},{3,1,5,2,6,4,0},{6,1,2,2,3,4,0},
};
static const uint8_t item_doors_tent_0004_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_tent_0004_collision={item_doors_tent_0004_collision_scalars,item_doors_tent_0004_collision_boxes,item_doors_tent_0004_collision_indices,0};
static const QlcgBuildingSocket item_extension_14043_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14043_d[]={{0,48,2}};
#define ITEM_ROW_item_doors_door_151 {QLCG_BUILDING_ITEM_GENERATED_BASE+621,QLCG_ITEM_DOOR,{"item_doors_door_151","门扇",&item_meshes[621],{1.1,1.45,0.06},{-0.55,0,-0.0285},{0.55,1.4464,0.0285},item_extension_14043_s,1,item_extension_14043_d,1,"tent_0004","tent_0004_room_1_upturned_skiff_closed_entrance_left",QLCG_BUILDING_ITEM,&item_doors_tent_0004_collision,4,0,qlcg_building_material_pool+8887,1,1},5575990,18,48,1.1,1.45,0}
#define ITEM_ROW_item_doors_door_153 {QLCG_BUILDING_ITEM_GENERATED_BASE+622,QLCG_ITEM_DOOR,{"item_doors_door_153","门扇",&item_meshes[622],{1.1,1.48,0.06},{-0.55,0,-0.0285},{0.55,1.477,0.0285},item_extension_14043_s,1,item_extension_14043_d,1,"tent_0004","tent_0004_room_1_net_wing_closed_entrance_left",QLCG_BUILDING_ITEM,&item_doors_tent_0004_collision,4,0,qlcg_building_material_pool+8887,1,1},5576302,18,48,1.1,1.48,0}
