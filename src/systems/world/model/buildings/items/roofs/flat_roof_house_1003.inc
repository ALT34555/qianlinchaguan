/* 自动生成的公共建筑物品 */
static const float item_flat_roof_house_1003_collision_scalars[]={
    3.75,0.25,0,0.75,-3.75,-0.25,-3.5,0.5,3.5,-3.25,2.75,2.25,
    1.75,1.25,-0.75,-1.25,-1.75,-2.25,-2.75,3,3.25,-0.5,1.5,2,
    2.5,
};
static const uint8_t item_flat_roof_house_1003_collision_boxes[][7]={
    {0,1,1,0,2,3,0},{0,4,1,1,2,3,0},{5,6,0,7,2,3,0},{5,8,0,7,2,3,0},{9,10,1,1,2,3,0},
    {9,11,1,1,2,3,0},{9,12,1,1,2,3,0},{9,13,1,1,2,3,0},{9,3,1,1,2,3,0},{9,1,1,1,2,3,0},
    {9,5,1,1,2,3,0},{9,14,1,1,2,3,0},{9,15,1,1,2,3,0},{9,16,1,1,2,3,0},{9,17,1,1,2,3,0},
    {9,18,1,1,2,3,0},{4,2,1,19,2,3,0},{20,2,1,19,2,3,0},{2,2,19,19,2,1,0},{20,15,1,11,11,19,0},
    {20,4,1,1,11,19,0},{21,6,8,7,11,19,0},{20,0,1,1,11,19,0},{20,20,1,1,11,19,0},{21,8,8,7,11,19,0},
    {9,10,1,1,11,19,0},{9,11,1,1,11,19,0},{9,12,1,1,11,19,0},{9,13,1,1,11,19,0},{9,3,1,1,11,19,0},
    {9,1,1,1,11,19,0},{9,5,1,1,11,19,0},{9,14,1,1,11,19,0},{9,15,1,1,11,19,0},{9,16,1,1,11,19,0},
    {9,17,1,1,11,19,0},{9,18,1,1,11,19,0},{4,2,1,19,11,19,0},{20,22,1,7,23,19,0},{20,10,1,1,11,19,0},
    {20,11,1,1,11,19,0},{8,22,7,7,2,10,0},{0,12,1,1,12,11,0},{0,13,1,1,12,11,0},{2,2,19,19,11,24,0},
};
static const uint8_t item_flat_roof_house_1003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,
};
static const QlcgBuildingColliderPool item_flat_roof_house_1003_collision={item_flat_roof_house_1003_collision_scalars,item_flat_roof_house_1003_collision_boxes,item_flat_roof_house_1003_collision_indices,0};
static const QlcgBuildingSocket item_extension_804_s[]={{"socket_surface_min",{-3.579126,0.16,-3.579126},{0,0,0,1},NULL,0},{"socket_surface_max",{3.579126,0.16,3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-3.579126,0,-3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_max",{3.579126,0,3.579126},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_804_d[]={{0,324,0}};
static const QlcgBuildingDraw item_extension_833_d[]={{0,900,0}};
static const QlcgBuildingSocket item_extension_877_s[]={{"socket_surface_min",{-3.76512,2.424079,-3.579126},{0,0,0,1},NULL,0},{"socket_surface_max",{3.393131,2.424079,3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-3.76512,2.264079,-3.579126},{0,0,0,1},NULL,0},{"socket_hang_00_max",{3.393131,2.264079,3.579126},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_877_d[]={{0,876,0}};
#define ITEM_ROW_item_roofs_flat_roof_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+742,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_1","平顶",&item_meshes[742],{7.2,0.64,7.2},{-3.6,0,-3.6},{3.6,0.64,3.6},item_extension_804_s,4,item_extension_804_d,1,"house_1003","house_1003_room_1_living_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_1003_collision,19,0,qlcg_building_material_pool+253318,2,1},6104038,200,324,7.2,0,7.2}
#define ITEM_ROW_item_roofs_flat_roof_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+749,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_2","平顶",&item_meshes[749],{7.2,0.83,7.2},{-3.6,0,-3.6},{3.6,0.83,3.6},item_extension_804_s,4,item_extension_833_d,1,"house_1003","house_1003_room_1_terrace_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_1003_collision,19,0,qlcg_building_material_pool+253340,2,1},6116110,584,900,7.2,0,7.2}
#define ITEM_ROW_item_roofs_flat_roof_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+758,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_3","平顶",&item_meshes[758],{7.57,2.9,7.2},{-3.785994,0,-3.6},{3.785994,2.904079,3.6},item_extension_877_s,4,item_extension_877_d,1,"house_1003","house_1003_room_1_catchment_unit_roof",QLCG_BUILDING_ITEM,&item_flat_roof_house_1003_collision,26,0,qlcg_building_material_pool+253239,3,20},6142762,426,876,7.57,0,7.2}
