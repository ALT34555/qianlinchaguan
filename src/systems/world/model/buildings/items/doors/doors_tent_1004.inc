/* 自动生成的公共建筑物品 */
static const float item_doors_tent_1004_collision_scalars[]={
    0,0.25,1,1.5,-0.25,2.25,0.5,1.75,
};
static const uint8_t item_doors_tent_1004_collision_boxes[][7]={
    {0,1,2,1,0,3,0},{0,4,2,1,0,3,0},{0,1,3,1,0,5,0},{0,4,3,1,0,5,0},{0,0,3,6,7,5,0},
};
static const uint8_t item_doors_tent_1004_collision_indices[]={
    0,1,2,3,4,
};
static const QlcgBuildingColliderPool item_doors_tent_1004_collision={item_doors_tent_1004_collision_scalars,item_doors_tent_1004_collision_boxes,item_doors_tent_1004_collision_indices,0};
static const QlcgBuildingSocket item_extension_14325_s[]={{"socket_rabbit_hole",{0,0.04,0.0475},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14325_d[]={{0,324,2}};
static const QlcgBuildingSocket item_extension_14326_s[]={{"socket_rabbit_hole",{0,0.04,-0.02856},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_14326_d[]={{0,1176,2}};
#define ITEM_ROW_item_doors_door_146 {QLCG_BUILDING_ITEM_GENERATED_BASE+352,QLCG_ITEM_DOOR,{"item_doors_door_146","小帐毛毡帘门",&item_meshes[352],{1.28,1.46,0.2},{-0.64,0,-0.1},{0.64,1.46,0.1},item_extension_14325_s,1,item_extension_14325_d,1,"tent_1004","tent_1004_door_1_felt",QLCG_BUILDING_ITEM,&item_doors_tent_1004_collision,2,0,qlcg_building_material_pool+47604,1,1},4447132,212,324,1.28,1.46,0}
#define ITEM_ROW_item_doors_double_door_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+353,QLCG_ITEM_DOOR,{"item_doors_double_door_1","小帐双扇木门",&item_meshes[353],{1.28,1.46,0.22},{-0.64,0,-0.10856},{0.64,1.46,0.10856},item_extension_14326_s,1,item_extension_14326_d,1,"tent_1004","tent_1004_door_1_wood",QLCG_BUILDING_ITEM,&item_doors_tent_1004_collision,2,0,qlcg_building_material_pool+253350,1,1},4450324,484,1176,1.28,1.46,0}
#define ITEM_ROW_item_doors_door_147 {QLCG_BUILDING_ITEM_GENERATED_BASE+354,QLCG_ITEM_DOOR,{"item_doors_door_147","大帐赭木双开门",&item_meshes[354],{2.36,2.36,0.22},{-1.18,0,-0.10856},{1.18,2.36,0.10856},item_extension_14326_s,1,item_extension_14326_d,1,"tent_1004","tent_1004_door_2_royal",QLCG_BUILDING_ITEM,&item_doors_tent_1004_collision,3,0,qlcg_building_material_pool+253350,1,3},4458484,484,1176,2.36,2.36,0}
#define ITEM_ROW_item_doors_door_148 {QLCG_BUILDING_ITEM_GENERATED_BASE+355,QLCG_ITEM_DOOR,{"item_doors_door_148","大帐厚重革甲门",&item_meshes[355],{2.36,2.21,0.22},{-1.18,0,-0.10856},{1.18,2.21,0.10856},item_extension_14326_s,1,item_extension_14326_d,1,"tent_1004","tent_1004_door_2_leather",QLCG_BUILDING_ITEM,&item_doors_tent_1004_collision,3,0,qlcg_building_material_pool+252990,5,3},4466644,484,1176,2.36,2.21,0}
