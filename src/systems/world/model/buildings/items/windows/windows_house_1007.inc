/* 自动生成的公共建筑物品 */
static const float item_windows_house_1007_collision_scalars[]={
    0.25,0,0.5,1.25,-0.25,1,-0.75,0.75,
};
static const uint8_t item_windows_house_1007_collision_boxes[][7]={
    {0,1,0,2,1,3,0},{4,1,0,2,1,3,0},{0,1,0,2,1,5,0},{4,1,0,2,1,5,0},{6,0,0,0,1,5,0},
    {7,0,0,0,1,5,0},
};
static const uint8_t item_windows_house_1007_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_windows_house_1007_collision={item_windows_house_1007_collision_scalars,item_windows_house_1007_collision_boxes,item_windows_house_1007_collision_indices,0};
static const QlcgBuildingDraw item_extension_1648_d[]={{0,120,0},{120,6,2,0,1}};
static const QlcgBuildingDraw item_extension_1530_d[]={{0,180,0}};
#define ITEM_ROW_item_windows_diamond_window_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+84,QLCG_ITEM_WINDOW,{"item_windows_diamond_window_1","菱格窗",&item_meshes[84],{0.96,1.14,0.07},{-0.48,0,-0.037},{0.48,1.14,0.037},NULL,0,item_extension_1648_d,2,"house_1007","house_1007_room_1_refraction_astral_diamond_window",QLCG_BUILDING_ITEM,&item_windows_house_1007_collision,2,0,qlcg_building_material_pool+3233,2,1},721096,76,126,0,0,0}
#define ITEM_ROW_item_windows_tray_shutter_window_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1335,QLCG_ITEM_WINDOW,{"item_windows_tray_shutter_window_1","托盘木扇窗",&item_meshes[1332],{1.48,1.14,0.41},{-0.741796,-0.04,-0.08725},{0.741796,1.1,0.32025},NULL,0,item_extension_1530_d,1,"house_1007","house_1007_room_1_velvet_rest_window_shade",QLCG_BUILDING_ITEM,&item_windows_house_1007_collision,4,0,qlcg_building_material_pool+253149,3,3},9522910,120,180,0,0,0}
