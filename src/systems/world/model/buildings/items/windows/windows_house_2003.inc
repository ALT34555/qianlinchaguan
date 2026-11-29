/* 自动生成的公共建筑物品 */
static const float item_windows_house_2003_collision_scalars[]={
    0.25,0,0.75,-0.25,0.5,-0.75,
};
static const uint8_t item_windows_house_2003_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{3,0,0,0,1,2,0},{2,0,0,0,4,2,0},{2,3,0,0,4,2,0},{5,1,0,4,4,2,0},
    {1,3,4,0,1,2,0},{2,0,0,0,1,2,0},{3,0,2,0,1,2,0},{2,3,0,0,1,2,0},{3,3,2,0,1,2,0},
};
static const uint8_t item_windows_house_2003_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,
};
static const QlcgBuildingColliderPool item_windows_house_2003_collision={item_windows_house_2003_collision_scalars,item_windows_house_2003_collision_boxes,item_windows_house_2003_collision_indices,0};
static const QlcgBuildingDraw item_extension_2208_d[]={{0,276,0}};
static const QlcgBuildingDraw item_extension_2211_d[]={{0,324,0}};
#define ITEM_ROW_item_windows_window_25 {QLCG_BUILDING_ITEM_GENERATED_BASE+599,QLCG_ITEM_WINDOW,{"item_windows_window_25","窗",&item_meshes[599],{1.02,0.65,0.46},{-0.51,0,-0.229},{0.51,0.65,0.229},NULL,0,item_extension_2208_d,1,"house_2003","house_2003_room_1_living",QLCG_BUILDING_ITEM,&item_windows_house_2003_collision,6,0,qlcg_building_material_pool+51362,4,1},5548726,156,276,0,0,0}
#define ITEM_ROW_item_windows_window_26 {QLCG_BUILDING_ITEM_GENERATED_BASE+600,QLCG_ITEM_WINDOW,{"item_windows_window_26","窗",&item_meshes[600],{1.22,0.8,0.46},{-0.61,0,-0.229},{0.61,0.8,0.229},NULL,0,item_extension_2211_d,1,"house_2003","house_2003_room_1_living",QLCG_BUILDING_ITEM,&item_windows_house_2003_collision,4,0,qlcg_building_material_pool+51280,4,7},5551150,174,324,0,0,0}
