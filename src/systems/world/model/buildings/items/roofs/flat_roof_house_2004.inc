/* 自动生成的公共建筑物品 */
static const float item_flat_roof_house_2004_collision_scalars[]={
    2.75,1.75,0.25,0,0.5,1.25,0.75,-0.25,-0.75,-1.25,-1.75,-2.75,
    2,2.5,2.25,-2.25,
};
static const uint8_t item_flat_roof_house_2004_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{0,5,2,2,3,4,0},{0,6,2,2,3,4,0},{0,2,2,2,3,4,0},{0,7,2,2,3,4,0},
    {0,8,2,2,3,4,0},{0,9,2,2,3,4,0},{0,10,2,2,3,4,0},{11,3,2,12,3,4,0},{3,7,13,1,3,2,0},
    {3,1,13,2,3,4,0},{14,14,2,2,3,2,0},{14,1,2,2,3,2,0},{14,5,2,2,3,2,0},{14,6,2,2,3,2,0},
    {14,2,2,2,3,2,0},{14,7,2,2,3,2,0},{14,8,2,2,3,2,0},{14,9,2,2,3,2,0},{14,10,2,2,3,2,0},
    {14,15,2,2,3,2,0},{7,3,14,13,3,2,0},
};
static const uint8_t item_flat_roof_house_2004_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,
};
static const QlcgBuildingColliderPool item_flat_roof_house_2004_collision={item_flat_roof_house_2004_collision_scalars,item_flat_roof_house_2004_collision_boxes,item_flat_roof_house_2004_collision_indices,0};
static const QlcgBuildingSocket item_extension_2537_s[]={{"socket_surface_min",{-2.864301,0.14,-1.823063},{0,0,0,1},NULL,0},{"socket_surface_max",{2.864301,0.14,1.753063},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-2.864301,0,-1.823057},{0,0,0,1},NULL,0},{"socket_hang_00_max",{2.864301,0,1.806057},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2537_d[]={{0,1008,0}};
static const QlcgBuildingSocket item_extension_2553_s[]={{"socket_surface_min",{-2.269446,0.27,-2.009509},{0,0,0,1},NULL,0},{"socket_surface_max",{2.269446,0.27,2.009509},{0,0,0,1},NULL,0},{"socket_hang_00_min",{-2.269446,0.15,-2.009509},{0,0,0,1},NULL,0},{"socket_hang_00_max",{2.269446,0.15,2.009509},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2553_d[]={{0,684,0}};
#define ITEM_ROW_item_roofs_flat_roof_13 {QLCG_BUILDING_ITEM_GENERATED_BASE+863,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_13","平顶",&item_meshes[862],{5.73,0.4,3.65},{-2.865,0,-1.8235},{2.865,0.395,1.8235},item_extension_2537_s,4,item_extension_2537_d,1,"house_2004","house_2004_room_2_loggia_upper_storey",QLCG_BUILDING_ITEM,&item_flat_roof_house_2004_collision,11,0,qlcg_building_material_pool+129667,1,1},6433018,672,1008,5.73,0,3.65}
#define ITEM_ROW_item_roofs_flat_roof_14 {QLCG_BUILDING_ITEM_GENERATED_BASE+864,QLCG_ITEM_ROOF,{"item_roofs_flat_roof_14","平顶",&item_meshes[863],{4.54,0.27,4.02},{-2.27,0,-2.01},{2.27,0.27,2.01},item_extension_2553_s,4,item_extension_2553_d,1,"house_2004","house_2004_room_2_belvedere_upper_storey",QLCG_BUILDING_ITEM,&item_flat_roof_house_2004_collision,11,0,qlcg_building_material_pool+253286,2,12},6443098,456,684,4.54,0,4.02}
