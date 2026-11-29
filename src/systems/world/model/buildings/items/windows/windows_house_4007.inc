/* 自动生成的公共建筑物品 */
static const float item_windows_house_4007_collision_scalars[]={
    0.25,0,0.5,0.75,-0.25,1,-0.75,
};
static const uint8_t item_windows_house_4007_collision_boxes[][7]={
    {0,1,0,2,1,3,0},{4,1,0,2,1,3,0},{1,4,2,0,1,5,0},{6,1,0,2,3,5,0},{3,1,0,2,3,5,0},
    {1,0,2,0,3,5,0},{0,0,0,0,3,5,0},{4,0,0,0,3,5,0},
};
static const uint8_t item_windows_house_4007_collision_indices[]={
    0,1,2,3,4,5,2,6,7,
};
static const QlcgBuildingColliderPool item_windows_house_4007_collision={item_windows_house_4007_collision_scalars,item_windows_house_4007_collision_boxes,item_windows_house_4007_collision_indices,0};
static const QlcgBuildingDraw item_extension_8897_d[]={{0,36,0}};
static const QlcgBuildingDraw item_extension_8958_d[]={{0,66,0}};
#define ITEM_ROW_item_windows_sighting_window_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+277,QLCG_ITEM_WINDOW,{"item_windows_sighting_window_1","观测窗",&item_meshes[277],{0.47,0.65,0.07},{-0.235,0,-0.035},{0.235,0.65,0.035},NULL,0,item_extension_8897_d,1,"house_4007","house_4007_yard_1_night_measure_adjustable_sighting_window",QLCG_BUILDING_ITEM,&item_windows_house_4007_collision,2,0,qlcg_building_material_pool+54,1,1},3340744,24,36,0.47,0.65,0}
#define ITEM_ROW_item_windows_mullion_window_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+608,QLCG_ITEM_WINDOW,{"item_windows_mullion_window_10","窗棂",&item_meshes[608],{1.12,0.98,0.25},{-0.56,0,-0.1225},{0.56,0.9825,0.1225},NULL,0,item_extension_8958_d,1,"house_4007","house_4007_room_4_observation_tower_closed_indigo_window",QLCG_BUILDING_ITEM,&item_windows_house_4007_collision,4,0,qlcg_building_material_pool+10824,2,3},5567542,44,66,0,0,0}
#define ITEM_ROW_item_windows_mullion_window_12 {QLCG_BUILDING_ITEM_GENERATED_BASE+609,QLCG_ITEM_WINDOW,{"item_windows_mullion_window_12","窗棂",&item_meshes[609],{0.91,0.98,0.25},{-0.455,0,-0.1225},{0.455,0.9825,0.1225},NULL,0,item_extension_8958_d,1,"house_4007","house_4007_room_4_observation_tower_closed_indigo_window",QLCG_BUILDING_ITEM,&item_windows_house_4007_collision,3,0,qlcg_building_material_pool+10824,2,7},5568202,44,66,0,0,0}
